// two_lock_queue_sharded.hpp -- TwoLockQueueSharded: two-lock queue + sharded node free-list.
//                               [YOU IMPLEMENT]
//
// TwoLockQueuePooled showed that a single free-list mutex (_f) becomes the new hot lock
// when thread count grows: every push AND every pop hits _f on every op, so contention
// is O(total_threads). Sharding splits the free-list into N independent buckets, each
// with its own mutex. A thread hashes its thread_id to pick a shard, so at most
// (total_threads / N) threads compete per bucket instead of all of them.
//
// At N >= total_threads, free-list contention approaches zero. The bench question is:
// how much does that help, and does the hash + array-index overhead eat the win?
//
// Design:
//   struct alignas(64) Shard { std::mutex lock; Node<T>* list = nullptr; };
//   std::array<Shard, N> _shards;
//
//   shardIndex() -- std::hash<std::thread::id>{}(this_thread::get_id()) % N
//   getNode()    -- lock _shards[shardIndex()], pop from shard; else new Node<T>()
//   freeNode()   -- lock _shards[shardIndex()], push onto shard
//
// Queue structure: identical to TwoLockQueue (dummy-node, _h/_t, atomic next,
//   release on publish / acquire on read -- do NOT change the ordering discipline).
//
// Destructor: drain the live queue first (same pattern as TwoLockQueue/Pooled),
//   then loop over all N shards and delete their free-list chains.
//
// Hypothesis: at high thread counts, sharding should close the gap between
//   TwoLockQueuePooled (free-list bottleneck) and TwoLockQueue (no pooling at all).

#ifndef SYNC_BENCH_TWO_LOCK_QUEUE_SHARDED_HPP
#define SYNC_BENCH_TWO_LOCK_QUEUE_SHARDED_HPP

#include <array>
#include <atomic>
#include <functional>
#include <mutex>
#include <thread>
#include <utility>

#include "nodes.hpp"

namespace sync_bench {

template <typename T, int N = 16>
class TwoLockQueueSharded {

    // Each shard: its own mutex + free-list head.
    // alignas(64) ensures no two shards share a cache line -- without it, locking
    // one shard's mutex would dirty the cache line holding the adjacent shard's mutex,
    // causing false sharing between threads that were supposed to be independent.
    struct alignas(64) Shard {
        std::mutex lock;
        Node<T>*   list = NULL;
    };

    std::mutex        _h;
    std::mutex        _t;
    std::array<Shard, N> _shards;   // N independent free-list buckets
    Node<T>* head;
    Node<T>* tail;

    // Map the calling thread to a shard index [0, N).
    // Cheap: one hash + one modulo. No lock needed -- pure function of thread_id.
    int shardIndex() const {
        return static_cast<int>(
            std::hash<std::thread::id>{}(std::this_thread::get_id()) % static_cast<size_t>(N)
        );
    }

public:
    // Allocate dummy head node, set tail = head.
    // _shards is default-initialized: each Shard::list starts null, each mutex unlocked.
    TwoLockQueueSharded() {
        head = new Node<T>();
        tail = head;
    }

    // Try to pop a node from this thread's shard. If the shard is empty, allocate fresh.
    // Must reset next to nullptr before returning (same discipline as Pooled variant).
    Node<T>* getNode() {
        {   
           auto& s = _shards[shardIndex()];
           auto& lock = s.lock;
           auto& freeList = s.list;
           std::lock_guard l(lock);
           if (freeList) {
            auto n = freeList;
            freeList = n->next.load(std::memory_order_relaxed);
            n->next.store(NULL, std::memory_order_relaxed);
            return n;
           }
        }
        return new Node<T>();
    }

    // Return n to this thread's shard's free-list.
    // n->value doesn't need clearing -- push overwrites it before use.
    void freeNode(Node<T>* n) {
        auto& s = _shards[shardIndex()];
        auto& lock = s.lock;
        auto& freeList = s.list;
        std::lock_guard l(lock);
        n->next.store(freeList, std::memory_order_relaxed);
        freeList = n;
    }

    // Enqueue v.
    // Hint: same structure as TwoLockQueuePooled::push -- just swap getNode() for the
    //   sharded version. The _t critical section and release-store are unchanged.
    bool push(const T& v) {
        auto n = getNode();
        n->value = v;
        std::lock_guard l(_t);
        tail->next.store(n, std::memory_order_release);
        tail = n;
        return true;
    }

    // Dequeue into out.
    // Hint: same structure as TwoLockQueuePooled::pop. freeNode(old) is called after
    //   releasing _h so the free-list lock is never held while _h is held.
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

    // Drain live queue under _h + _t (dummy node + any remaining items).
    // Then drain each shard's free-list (loop over _shards[0..N-1]).
    ~TwoLockQueueSharded() {
        {
            std::lock_guard l1(_h);
            std::lock_guard l2(_t);
            while(head) {
                auto old = head;
                head = head->next.load(std::memory_order_acquire);
                delete old;
            }
        }
        for (int i = 0; i < N ; i++ ) {
            auto& lock = _shards[i].lock;
            auto freeList = _shards[i].list;
            std::lock_guard l(lock);
            while(freeList) {
                auto old = freeList;
                freeList = freeList->next.load(std::memory_order_acquire);
                delete old;
            }
        }
    }
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_TWO_LOCK_QUEUE_SHARDED_HPP
