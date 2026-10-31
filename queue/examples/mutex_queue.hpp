// mutex_queue.hpp -- MutexQueue: 1 lock + std::queue (deque, chunk-amortized allocation).

#ifndef SYNC_BENCH_MUTEX_QUEUE_HPP
#define SYNC_BENCH_MUTEX_QUEUE_HPP

#include <mutex>
#include <queue>
#include <utility>

namespace sync_bench {

template <typename T>
class MutexQueue {
    std::mutex _m;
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
