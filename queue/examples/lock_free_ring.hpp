// lock_free_ring.hpp -- LockFreeRing: bounded MPMC ring buffer, no locks, no allocation.
//
// Every other variant in this lab is an unbounded linked list: push allocates a node,
// pop frees one. The pooling experiments (TwoLockQueuePooled / Sharded / LFPool) all tried
// to make that allocation cheaper. This variant deletes the question -- the storage is a
// fixed array allocated once in the constructor, so the steady state touches no allocator
// at all.
//
// This is Dmitry Vyukov's bounded MPMC queue. Each cell carries a sequence number that
// encodes whose turn it is:
//
//   seq == pos          -> cell is free, a producer at ticket `pos` may write it
//   seq == pos + 1      -> cell is full, a consumer at ticket `pos` may read it
//   seq <  pos          -> producer has lapped the consumers: queue is FULL
//   seq <  pos + 1      -> consumer has caught the producers: queue is EMPTY
//
// push() and pop() each do one CAS on a shared counter (_enq / _deq) to claim a ticket,
// then one release-store on the cell they own. No thread ever waits for another to finish:
// a stalled producer blocks only the single cell it claimed, not the queue.
//
// Two honest caveats for anyone comparing the numbers to the linked variants:
//
//   1. This queue is BOUNDED. push() returns false when full instead of growing. That is
//      a different contract -- it applies backpressure. The benchmark harness spins on
//      false, so a full ring shows up as producer spin time, not as an error.
//
//   2. Cells are deliberately NOT padded to a cache line. This is the canonical Vyukov
//      layout, and with T = int64_t four cells share a 64-byte line, so producers holding
//      consecutive tickets do contend. Padding trades that false sharing for 4x the cache
//      footprint; which wins depends on Capacity and thread count. Measure, don't assume.

#ifndef SYNC_BENCH_LOCK_FREE_RING_HPP
#define SYNC_BENCH_LOCK_FREE_RING_HPP

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace sync_bench {

template <typename T, size_t Capacity = 1024>
class LockFreeRing {
    static_assert(Capacity >= 2, "Capacity must be at least 2");
    static_assert((Capacity & (Capacity - 1)) == 0,
                  "Capacity must be a power of two (the index wrap uses a mask)");

    struct Cell {
        std::atomic<size_t> seq;
        T value{};
    };

    // _enq and _deq are on their own cache lines: producers hammer one, consumers the
    // other, and sharing a line between them would serialise the two ends for no reason.
    alignas(64) Cell _buf[Capacity];
    alignas(64) std::atomic<size_t> _enq{0};
    alignas(64) std::atomic<size_t> _deq{0};

    static constexpr size_t MASK = Capacity - 1;

public:
    LockFreeRing() {
        // Cell i starts "free for the producer holding ticket i".
        for (size_t i = 0; i < Capacity; ++i)
            _buf[i].seq.store(i, std::memory_order_relaxed);
    }

    LockFreeRing(const LockFreeRing&) = delete;
    LockFreeRing& operator=(const LockFreeRing&) = delete;

    bool push(const T& v) {
        Cell* c;
        size_t pos = _enq.load(std::memory_order_relaxed);
        for (;;) {
            c = &_buf[pos & MASK];
            size_t seq = c->seq.load(std::memory_order_acquire);
            // Signed difference: `pos` and `seq` both wrap, the difference does not.
            intptr_t diff = static_cast<intptr_t>(seq) - static_cast<intptr_t>(pos);
            if (diff == 0) {
                // Cell is free and it is our turn -- try to claim ticket `pos`.
                if (_enq.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed))
                    break;
                // CAS failed: another producer took this ticket, `pos` was reloaded.
            } else if (diff < 0) {
                return false;                                  // full
            } else {
                pos = _enq.load(std::memory_order_relaxed);    // stale ticket, re-read
            }
        }
        c->value = v;
        // Release: publishes the value to whichever consumer picks up ticket `pos`.
        c->seq.store(pos + 1, std::memory_order_release);
        return true;
    }

    // Same as push(const T&), moving v into the cell. v is only moved from when the
    // push succeeds, so a caller may retry with the same object after `false`.
    bool push(T&& v) {
        Cell* c;
        size_t pos = _enq.load(std::memory_order_relaxed);
        for (;;) {
            c = &_buf[pos & MASK];
            size_t seq = c->seq.load(std::memory_order_acquire);
            // Signed difference: `pos` and `seq` both wrap, the difference does not.
            intptr_t diff = static_cast<intptr_t>(seq) - static_cast<intptr_t>(pos);
            if (diff == 0) {
                // Cell is free and it is our turn -- try to claim ticket `pos`.
                if (_enq.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed))
                    break;
                // CAS failed: another producer took this ticket, `pos` was reloaded.
            } else if (diff < 0) {
                return false;                                  // full
            } else {
                pos = _enq.load(std::memory_order_relaxed);    // stale ticket, re-read
            }
        }
        c->value = std::move(v);
        // Release: publishes the value to whichever consumer picks up ticket `pos`.
        c->seq.store(pos + 1, std::memory_order_release);
        return true;
    }

    bool pop(T& out) {
        Cell* c;
        size_t pos = _deq.load(std::memory_order_relaxed);
        for (;;) {
            c = &_buf[pos & MASK];
            size_t seq = c->seq.load(std::memory_order_acquire);
            intptr_t diff = static_cast<intptr_t>(seq) - static_cast<intptr_t>(pos + 1);
            if (diff == 0) {
                if (_deq.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed))
                    break;
            } else if (diff < 0) {
                return false;                                  // empty
            } else {
                pos = _deq.load(std::memory_order_relaxed);
            }
        }
        out = std::move(c->value);
        // Hand the cell to the producer one full lap ahead.
        c->seq.store(pos + Capacity, std::memory_order_release);
        return true;
    }

    // Nothing to free: _buf is a member array, and T is destroyed with it.
    ~LockFreeRing() = default;
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_LOCK_FREE_RING_HPP