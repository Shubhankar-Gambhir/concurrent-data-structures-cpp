// ranked_mutex.hpp -- std::mutex with a lock-rank check, in the spirit of HotSpot's
// Mutex ranks.
//
// Every ranked_mutex has a rank and a name. The rule: a thread may acquire a mutex only
// if its rank is strictly lower than every rank it already holds, so locks are always
// taken from high rank (outer) to low rank (inner). Two code paths that each follow the
// rule can never form a lock-order cycle, and a path that breaks it is reported the first
// time it runs, whether or not another thread is anywhere near a deadlock:
//
//   ranked_mutex: acquiring "A" (rank 20) while holding "B" (rank 10)
//
// followed by std::abort(). Equal ranks are a violation too, which also catches a thread
// locking the same mutex twice.
//
// Checks are on unless NDEBUG is defined, like assert. With NDEBUG, ranked_mutex is a bare
// std::mutex: the constructor ignores its arguments, nothing is stored, and lock/unlock
// forward directly (sizeof(ranked_mutex) == sizeof(std::mutex)).
//
// In checked builds each thread keeps a fixed list of the ranked mutexes it holds (up to
// kMaxHeld). unlock() may release them in any order. try_lock() skips the rank check,
// because a lock that never waits cannot deadlock, but a successful try_lock is recorded
// like any other acquisition.
//
// Meets the Lockable requirements, so std::lock_guard, std::unique_lock,
// std::scoped_lock and std::condition_variable_any work with it.

#ifndef SYNC_BENCH_RANKED_MUTEX_HPP
#define SYNC_BENCH_RANKED_MUTEX_HPP

#include <mutex>

#ifndef NDEBUG
#include <cstdio>
#include <cstdlib>
#endif

namespace sync_bench {

class ranked_mutex {
public:
    ranked_mutex(const ranked_mutex&) = delete;
    ranked_mutex& operator=(const ranked_mutex&) = delete;

    friend class ranked_condition_variable;     // waits on _m directly

#ifdef NDEBUG
    ranked_mutex(int /*rank*/, const char* /*name*/) {}

    void lock() { _m.lock(); }
    bool try_lock() { return _m.try_lock(); }
    void unlock() { _m.unlock(); }

private:
    std::mutex _m;
#else
    static constexpr int kMaxHeld = 16;

    ranked_mutex(int rank, const char* name) : _rank(rank), _name(name) {}

    int rank() const { return _rank; }
    const char* name() const { return _name; }

    void lock() {
        check_rank(/*waiting=*/false);
        Held& h = held();
        check_capacity(h);
        _m.lock();
        h.m[h.n++] = this;
    }

    bool try_lock() {
        if (!_m.try_lock()) return false;
        Held& h = held();
        check_capacity(h);
        h.m[h.n++] = this;
        return true;
    }

    void unlock() {
        Held& h = held();
        int i = 0;
        while (i < h.n && h.m[i] != this) ++i;
        if (i == h.n) {
            std::fprintf(stderr, "ranked_mutex: unlocking \"%s\" which this thread does not hold\n", _name);
            std::abort();
        }
        h.m[i] = h.m[--h.n];       // order in the list does not matter
        _m.unlock();
    }

private:
    // No member initializers on purpose: thread_local storage is zero-initialized, so n
    // starts at 0 anyway, and a trivial default constructor spares every lock() a check of
    // a lazy-initialization guard for the thread_local below.
    struct Held {
        const ranked_mutex* m[kMaxHeld];
        int n;
    };

    static Held& held() {
        thread_local Held h;
        return h;
    }

    // A wait will reacquire this mutex while still holding all the others.
    // Ordinary lock() must include this mutex to catch recursive locking.
    void check_rank(bool waiting) const {
        const Held& h = held();
        const ranked_mutex* lowest = nullptr;
        for (int i = 0; i < h.n; ++i) {
            const auto* m = h.m[i];
            if (waiting && m == this) continue;
            if (lowest == nullptr || m->_rank < lowest->_rank) lowest = m;
        }
        if (lowest != nullptr && _rank >= lowest->_rank) {
            std::fprintf(stderr, "%s \"%s\" (rank %d) while holding \"%s\" (rank %d)\n",
                         waiting ? "ranked_condition_variable: waiting on" : "ranked_mutex: acquiring",
                         _name, _rank, lowest->_name, lowest->_rank);
            std::abort();
        }
    }

    static void check_capacity(const Held& h) {
        if (h.n == kMaxHeld) {
            std::fprintf(stderr, "ranked_mutex: more than %d locks held\n", kMaxHeld);
            std::abort();
        }
    }

    std::mutex _m;
    int _rank;
    const char* _name;
#endif
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_RANKED_MUTEX_HPP
