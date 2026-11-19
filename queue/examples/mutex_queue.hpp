// mutex_queue.hpp -- MutexQueue: 1 lock + std::queue (deque, chunk-amortized allocation).

#ifndef SYNC_BENCH_MUTEX_QUEUE_HPP
#define SYNC_BENCH_MUTEX_QUEUE_HPP

#include <mutex>
#include <queue>
#include <utility>

#include "ranked_slot.hpp"

namespace sync_bench {

// Mutex defaults to std::mutex; ranked_mutex (locking/) gets rank 10, name "queue".
template <typename T, typename Mutex = std::mutex>
class MutexQueue {
    RankedSlot<Mutex> _m{10, "queue"};
    std::queue<T> _q;
public:
    bool push(const T& v) {
        std::lock_guard l(_m);
        _q.push(v);
        return true;
    }
    bool push(T&& v) {
        std::lock_guard l(_m);
        _q.push(std::move(v));
        return true;
    }
    bool pop(T& out) {
        std::lock_guard l(_m);
        if(!_q.empty()) {
            out = std::move(_q.front());
            _q.pop();
            return true;
        }
        return false;
    }
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_MUTEX_QUEUE_HPP
