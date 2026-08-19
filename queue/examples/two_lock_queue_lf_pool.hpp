// two_lock_queue_lf_pool.hpp -- TwoLockQueueLFPool: two-lock queue + lock-free node pool.
//
// *** THIS VARIANT IS INCORRECT ON PURPOSE. DO NOT COPY IT INTO ANYTHING REAL. ***
//
// It is the textbook Treiber stack, and it loses and duplicates items under multi-producer
// load. It is kept in the repo as a reproducible ABA demonstration -- `make aba-demo`
// measures exactly which producer/consumer mixes break it and by how much. It is therefore
// excluded from `make test-queue` and `make bench-queue`; the corrected version with a
// version-tagged head pointer lives in two_lock_queue_lf_pool_tagged.hpp.
//
// TwoLockQueueSharded showed that sharding the free-list lock recovers some of the
// pooling penalty but never beats raw new/delete. The remaining question: is the lock
// itself the last problem, or is pooling a dead end for this workload entirely?
//
// This variant removes the lock from the free-list entirely and replaces it with a
// Treiber stack: a lock-free LIFO built on compare-and-exchange (CAS) retry loops.
//
// Design:
//   std::atomic<Node<T>*> _freeList{nullptr};  // CAS-protected, no mutex
//
//   getNode(): Treiber stack pop
//     loop:
//       old = _freeList.load(acquire)
//       if (!old) return new Node<T>()
//       next = old->next.load(relaxed)
//       if (CAS(_freeList, old, next, acq_rel, acquire)) { reset old->next; return old; }
//       // CAS failed: another thread raced us; retry
//
//   freeNode(): Treiber stack push
//     loop:
//       head = _freeList.load(relaxed)
//       n->next.store(head, relaxed)
//       if (CAS(_freeList, head, n, acq_rel, relaxed)) return;
//       // CAS failed: retry
//
// The queue's own _h/_t locks and atomic next release/acquire are UNCHANGED.
//
// ABA hazard (measured, not hypothetical -- see aba_demo.cpp):
//   Thread A reads _freeList = N, gets preempted.
//   Thread B pops N, uses it in push/pop cycle, returns N to the free-list.
//   _freeList = N again. Thread A's CAS(_freeList, N, N->next) succeeds,
//   but N->next may now be stale (the value A read belongs to B's push, not
//   the current list linkage). This is the classic Treiber ABA problem.
//
//   It was tempting to write this off as a theoretical hazard that a short benchmark run
//   would never hit. It is not. `make aba-demo` corrupts 20 out of 20 trials at 8P x 1C,
//   losing 83% of the items pushed. Two conditions govern it:
//
//     - At least two producers. getNode() is only reached from push(), so a single
//       producer never races the pop side and the bug cannot occur at any consumer count.
//     - A shallow free list. One consumer starves the pool to a node or two, so the same
//       node returns to the top of the stack almost immediately and lands inside another
//       thread's compare-exchange window.
//
//   Balanced mixes sit in between: 3 of 20 trials at both 4P x 4C and 8P x 8C.

#ifndef SYNC_BENCH_TWO_LOCK_QUEUE_LF_POOL_HPP
#define SYNC_BENCH_TWO_LOCK_QUEUE_LF_POOL_HPP

#include <atomic>
#include <mutex>
#include <utility>

#include "nodes.hpp"

namespace sync_bench {

template <typename T>
class TwoLockQueueLFPool {
    std::mutex _h;
    std::mutex _t;
    std::atomic<Node<T>*> _freeList{nullptr};
    Node<T>* head;
    Node<T>* tail;

public:
    TwoLockQueueLFPool() {
        head = new Node<T>();
        tail = head;
    }

    // Treiber stack pop. Retry until CAS succeeds or the list is empty.
    // ABA note: we do not mitigate ABA here; see header comment.
    Node<T>* getNode() {
        Node<T>* old = _freeList.load(std::memory_order_acquire);
        for (;;) {
            if (old == NULL) return new Node<T>();
            Node<T>* next = old->next.load(std::memory_order_relaxed);
            // On failure compare_exchange_weak reloads `old` for us, so the loop
            // re-tests the NULL case with the fresh head.
            if (_freeList.compare_exchange_weak(old, next,
                                                std::memory_order_acq_rel,
                                                std::memory_order_acquire)) {
                old->next.store(NULL, std::memory_order_relaxed);
                return old;
            }
        }
    }

    // Treiber stack push. Retry until CAS succeeds.
    void freeNode(Node<T>* n) {
        Node<T>* head_ = _freeList.load(std::memory_order_relaxed);
        do {
            n->next.store(head_, std::memory_order_relaxed);
        } while (!_freeList.compare_exchange_weak(head_, n,
                                                  std::memory_order_acq_rel,
                                                  std::memory_order_relaxed));
    }

    // Identical to TwoLockQueuePooled::push, just uses this class's getNode().
    bool push(const T& v) {
        Node<T>* n = getNode();
        n->value = v;
        std::lock_guard l(_t);
        tail->next.store(n, std::memory_order_release);
        tail = n;
        return true;
    }

    // Identical to TwoLockQueuePooled::pop, just uses this class's freeNode().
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

    // Drain the live queue, then the free list. No threads are running here, so the
    // free list can be walked with relaxed loads.
    ~TwoLockQueueLFPool() {
        {
            std::lock_guard l1(_h);
            std::lock_guard l2(_t);
            while (head) {
                auto old = head;
                head = head->next.load(std::memory_order_acquire);
                delete old;
            }
        }
        Node<T>* f = _freeList.load(std::memory_order_acquire);
        while (f) {
            auto old = f;
            f = f->next.load(std::memory_order_relaxed);
            delete old;
        }
    }
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_TWO_LOCK_QUEUE_LF_POOL_HPP
