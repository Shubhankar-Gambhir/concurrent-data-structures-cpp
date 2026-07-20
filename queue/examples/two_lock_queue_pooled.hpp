// two_lock_queue_pooled.hpp -- TwoLockQueuePooled: two-lock queue + shared node free-list.
//                              [YOU IMPLEMENT]
//
// Combine TwoLockQueue (two locks _h/_t, Node<T> with atomic next, release/acquire) with
// a shared node free-list. The free list is touched by producers (getNode, under _t) AND
// consumers (freeNode, under _h), so it needs its OWN synchronization -- a third mutex _f.
//
// Reuse the free-list pattern from MutexLinkedQueuePooled:
//   - check freeList INSIDE the _f lock (avoid the TOCTOU/NULL-deref)
//   - reset a reused node's link: n->next.store(nullptr, std::memory_order_relaxed)
//   - allocate outside the lock; destructor drains BOTH the live list and the free list
//
// Hypothesis to test: a third lock both ends hit on every op makes the free-list head a
// contention point, so pooling may not help (or may hurt) at high thread counts.

#ifndef SYNC_BENCH_TWO_LOCK_QUEUE_POOLED_HPP
#define SYNC_BENCH_TWO_LOCK_QUEUE_POOLED_HPP

#include <atomic>
#include <mutex>
#include <utility>

#include "nodes.hpp"

namespace sync_bench {

template <typename T>
class TwoLockQueuePooled {
    std::mutex _h;
    std::mutex _t;
    std::mutex _f;
    Node<T>* head;
    Node<T>* tail;
    Node<T>* freeList;

public:
    TwoLockQueuePooled() {
        head = new Node<T>();
        tail = head;
        freeList = NULL;
    }
    
        Node<T>* getNode() {
        {   
            std::lock_guard l(_f);
            if (freeList) {
                Node<T>* n = freeList;
                freeList = freeList->next.load(std::memory_order_relaxed);
                n->next.store(NULL, std::memory_order_relaxed);
                return n;
            }
        }
        return new Node<T>();
    }

    void freeNode(Node<T>* n) {
        std::lock_guard l(_f);
        n->next.store(freeList, std::memory_order_relaxed) ;
        freeList = n;
    }

    bool push(const T& v) {
        Node<T>* n = getNode();
        n->value = v;
        std::lock_guard l(_t);
        tail->next.store(n, std::memory_order_release);
        tail = n;
        return true;
    }

    bool pop(T& out) {
        Node<T>* old;
        {
            std::lock_guard l(_h);
            auto n = head->next.load(std::memory_order_acquire);
            if (n == NULL) return false;
            out = std::move(n->value);
            old = head;
            head = n;
        }
        freeNode(old);
        return true;
    }

    ~TwoLockQueuePooled() {
        {
            std::lock_guard l1(_h);
            std::lock_guard l2(_t);
            while(head) {
                auto old = head;
                head = head->next.load(std::memory_order_acquire);
                delete old;
            }
        }
        {
            std::lock_guard l(_f);
            while(freeList) {
                auto old = freeList;
                freeList = freeList->next.load(std::memory_order_acquire);
                delete old;
            }
        }
    }
};

}  // namespace sync_bench


#endif  // SYNC_BENCH_TWO_LOCK_QUEUE_POOLED_HPP
