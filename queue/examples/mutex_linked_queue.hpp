// mutex_linked_queue.hpp -- MutexLinkedQueue: 1 lock + linked list.
//
// Same dummy-node linked list as TwoLockQueue; the ONLY difference is that one lock
// guards both ends. Isolates lock-count (vs TwoLockQueue) and deque-vs-linked-list
// (vs MutexQueue). Since one lock orders everything, `next` needs no atomic ordering.

#ifndef SYNC_BENCH_MUTEX_LINKED_QUEUE_HPP
#define SYNC_BENCH_MUTEX_LINKED_QUEUE_HPP

#include <mutex>
#include <utility>

#include "nodes.hpp"

namespace sync_bench {

template <typename T>
class MutexLinkedQueue {
    std::mutex _m;
    NodeNA<T>* head;
    NodeNA<T>* tail;
public:
    MutexLinkedQueue() {
        head = new NodeNA<T>();
        tail = head;
    }

    bool push(const T& v) {
        NodeNA<T>* n = new NodeNA<T>(v);
        std::lock_guard l(_m);
        tail->next = n;
        tail = n;
        return true;
    }

    bool push(T&& v) {
        NodeNA<T>* n = new NodeNA<T>(std::move(v));
        std::lock_guard l(_m);
        tail->next = n;
        tail = n;
        return true;
    }

    bool pop(T& out) {
        NodeNA<T>* old;
        {
            std::lock_guard l(_m);
            auto n = head->next;
            if (n == NULL) return false;
            out = std::move(n->value);
            old = head;
            head = n;
        }
        delete old;
        return true;
    }

    ~MutexLinkedQueue() {
        T out;
        while(pop(out));
        delete head;
    }
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_MUTEX_LINKED_QUEUE_HPP
