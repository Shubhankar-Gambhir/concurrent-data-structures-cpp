// two_lock_queue.hpp -- TwoLockQueue: Michael-Scott two-lock queue.
//
// Separate head (_h) and tail (_t) locks so a producer and a consumer can operate at
// once. The `next` link is atomic: release on publish in push, acquire on read in pop,
// which makes the empty-boundary handoff race-free (see nodes.hpp / the queue post).

#ifndef SYNC_BENCH_TWO_LOCK_QUEUE_HPP
#define SYNC_BENCH_TWO_LOCK_QUEUE_HPP

#include <atomic>
#include <mutex>
#include <utility>

#include "nodes.hpp"
#include "ranked_slot.hpp"

namespace sync_bench {

// Mutex defaults to std::mutex. With ranked_mutex (locking/), the tail lock ranks above
// the head lock; push and pop never hold both, so neither ever nests.
template <typename T, typename Mutex = std::mutex>
class TwoLockQueue {
    RankedSlot<Mutex> _h{10, "queue head"};
    RankedSlot<Mutex> _t{20, "queue tail"};
    Node<T>* head;
    Node<T>* tail;

public:
    TwoLockQueue() {
        head = new Node<T>();
        tail = head;
    }

    bool push(const T& v) {
        Node<T>* n = new Node<T>(v);
        std::lock_guard l(_t);
        tail->next.store(n, std::memory_order_release);
        tail = n;
        return true;
    }

    bool push(T&& v) {
        Node<T>* n = new Node<T>(std::move(v));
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
        delete old;
        return true;
    }

    ~TwoLockQueue() {
        T out;
        while(pop(out));
        delete head;
    }
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_TWO_LOCK_QUEUE_HPP
