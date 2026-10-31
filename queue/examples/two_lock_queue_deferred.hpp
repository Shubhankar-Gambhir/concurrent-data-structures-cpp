// two_lock_queue_deferred.hpp -- TwoLockQueueDeferred: TwoLockQueue with the value
// moved out AFTER the head lock is released.
//
// In TwoLockQueue, pop moves the value out while holding the head lock, so every other
// consumer waits for that copy. For an N-byte payload that is N bytes of work inside
// the critical section. Here the lock only covers unlinking; the move happens outside.
//
// The catch is lifetime. After unlock, the node holding our value (n, the new dummy)
// can be unlinked by the next consumer, which would free it while we are still reading
// it. So a node is freed only after BOTH:
//   (a) its value has been moved out, and
//   (b) it has been unlinked as the old dummy.
// Each event drops one reference; the thread that drops the last one deletes the node.
// No thread ever waits for another. The initial dummy starts at one reference because
// it has no value to read. acq_rel on the decrement orders the reader's move before
// the delete, whichever thread performs it.
//
// push is TwoLockQueue's: the copy into the node already happens before the tail lock.

#ifndef SYNC_BENCH_TWO_LOCK_QUEUE_DEFERRED_HPP
#define SYNC_BENCH_TWO_LOCK_QUEUE_DEFERRED_HPP

#include <atomic>
#include <mutex>
#include <utility>

namespace sync_bench {

template <typename T>
class TwoLockQueueDeferred {
    struct NodeD {
        T value{};
        std::atomic<NodeD*> next{nullptr};
        std::atomic<int> refs{2};   // (a) value read + (b) unlinked as dummy
        NodeD() = default;
        explicit NodeD(const T& v) : value(v) {}
        explicit NodeD(T&& v) : value(std::move(v)) {}
    };

    std::mutex _h;
    std::mutex _t;
    NodeD* head;
    NodeD* tail;

    static void release(NodeD* x) {
        if (x->refs.fetch_sub(1, std::memory_order_acq_rel) == 1) delete x;
    }

    void link(NodeD* n) {
        std::lock_guard l(_t);
        tail->next.store(n, std::memory_order_release);
        tail = n;
    }

public:
    TwoLockQueueDeferred() {
        head = new NodeD();
        head->refs.store(1, std::memory_order_relaxed);   // no value to read
        tail = head;
    }

    TwoLockQueueDeferred(const TwoLockQueueDeferred&) = delete;
    TwoLockQueueDeferred& operator=(const TwoLockQueueDeferred&) = delete;

    bool push(const T& v) {
        link(new NodeD(v));
        return true;
    }

    bool push(T&& v) {
        link(new NodeD(std::move(v)));
        return true;
    }

    bool pop(T& out) {
        NodeD* n;
        NodeD* old;
        {
            std::lock_guard l(_h);
            n = head->next.load(std::memory_order_acquire);
            if (n == nullptr) return false;
            old = head;
            head = n;
        }
        out = std::move(n->value);   // outside the lock: the point of this variant
        release(n);                  // (a) for n
        release(old);                // (b) for old
        return true;
    }

    ~TwoLockQueueDeferred() {
        T out;
        while (pop(out));
        delete head;   // its value was read; only its (b) reference is left
    }
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_TWO_LOCK_QUEUE_DEFERRED_HPP
