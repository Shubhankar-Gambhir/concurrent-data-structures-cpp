// queue.hpp -- umbrella header for the concurrent MPMC queue variants.
//
// Each variant satisfies the same contract:
//   bool push(const T& v);   // enqueue; returns false only when full (bounded variants)
//   bool push(T&& v);        // same, moving v in (Part 3 variants: MutexQueue,
//                            // MutexLinkedQueue, TwoLockQueue[Deferred], LockFreeRing)
//   bool pop(T& out);        // dequeue into out; returns false when empty
//
// ranked_slot.hpp lets MutexQueue and TwoLockQueue take a Mutex type (std::mutex by
// default; locking/ranked_mutex.hpp for the lock-rank benchmark).
//
// payload.hpp holds the payload types (int64_t, Bytes<N>, std::string) used by the
// tests and the benchmark.
//
// One file per variant (this header just pulls them all in):
//   mutex_queue.hpp                -- MutexQueue<T>            1 lock, std::queue (deque)
//   mutex_linked_queue.hpp         -- MutexLinkedQueue<T>      1 lock, linked list
//   mutex_linked_queue_pooled.hpp  -- MutexLinkedQueuePooled<T> 1 lock + node free-list
//   two_lock_queue.hpp             -- TwoLockQueue<T>          2 locks, linked list
//   two_lock_queue_deferred.hpp    -- TwoLockQueueDeferred<T>  2 locks, value moved out after unlock
//   two_lock_queue_pooled.hpp      -- TwoLockQueuePooled<T>    2 locks + shared free-list
//   two_lock_queue_sharded.hpp     -- TwoLockQueueSharded<T,N> 2 locks + N-shard free-list
//   two_lock_queue_lf_pool.hpp     -- TwoLockQueueLFPool<T>   2 locks + Treiber pool  [BROKEN: ABA]
//   two_lock_queue_lf_pool_tagged.hpp -- TwoLockQueueLFPoolTagged<T>  Treiber pool + version tag
//   lock_free_ring.hpp             -- LockFreeRing<T,Cap>     no locks, bounded, no allocation
//
// All variants are unbounded except LockFreeRing, whose push() returns false when full.
//
// Acceptance: `make test-queue` -> ALL PASS, clean under -Wall -Wextra.

#ifndef SYNC_BENCH_QUEUE_HPP
#define SYNC_BENCH_QUEUE_HPP

#include "payload.hpp"
#include "mutex_queue.hpp"
#include "mutex_linked_queue.hpp"
#include "mutex_linked_queue_pooled.hpp"
#include "two_lock_queue.hpp"
#include "two_lock_queue_deferred.hpp"
#include "two_lock_queue_pooled.hpp"
#include "two_lock_queue_sharded.hpp"
#include "two_lock_queue_lf_pool.hpp"
#include "two_lock_queue_lf_pool_tagged.hpp"
#include "lock_free_ring.hpp"

#endif  // SYNC_BENCH_QUEUE_HPP
