// mutex_linked_queue_pooled.hpp -- MutexLinkedQueuePooled: 1 lock + node free-list.
//
// Like MutexLinkedQueue, but instead of new/delete per item, reuse popped nodes via a
// free-list stack (guarded by its own lock _f). Isolates the per-item malloc cost.
// Node acquisition happens inside a lock now (you must hold _f to touch the free list),
// so the critical section is a bit longer -- that trade is what the bench measures.

#ifndef SYNC_BENCH_MUTEX_LINKED_QUEUE_POOLED_HPP
#define SYNC_BENCH_MUTEX_LINKED_QUEUE_POOLED_HPP

#include <mutex>
#include <utility>

#include "nodes.hpp"

namespace sync_bench {

template <typename T>
class MutexLinkedQueuePooled {
    std::mutex _m;
    std::mutex _f;
    NodeNA<T>* head;
    NodeNA<T>* tail;
    NodeNA<T>* freeList;

public:
    MutexLinkedQueuePooled() {
        head = new NodeNA<T>();
        tail = head;
        freeList = NULL;
    }

    NodeNA<T>* getNode() {
        {
            std::lock_guard l(_f);
            if (freeList) {
                NodeNA<T>* n = freeList;
                freeList = freeList->next;
                n->next = NULL;
                return n;
            }
        }
        return new NodeNA<T>();
    }

    void freeNode(NodeNA<T>* n) {
        std::lock_guard l(_f);
        n->next = freeList;
        freeList = n;
    }

    bool push(const T& v) {
        NodeNA<T>* n = getNode();
        n->value = v;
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
        freeNode(old);
        return true;
    }

    ~MutexLinkedQueuePooled() {
        {
            std::lock_guard l(_m);
            while(head) {
                auto old = head;
                head = head->next;
                delete old;
            }
        }
        {
            std::lock_guard l(_f);
            while(freeList) {
                auto old = freeList;
                freeList = freeList->next;
                delete old;
            }
        }
    }
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_MUTEX_LINKED_QUEUE_POOLED_HPP
