// ranked_condition_variable.hpp -- std::condition_variable for ranked_mutex, with the rank
// check made before the thread goes to sleep.
//
// A wait releases its mutex and takes it back later, while the thread keeps every other lock
// it holds. That is an acquisition, so the mutex must rank below all of them:
//
//   ranked_condition_variable: waiting on "A" (rank 20) while holding "B" (rank 10)
//
// followed by std::abort(). A check made when the mutex is reacquired never runs if nobody
// wakes the thread, which is what happens when the notifier needs B. The check runs only when
// the thread is about to wait, not when a predicate is already true. It cannot tell whether
// the notifier needs a lock that the waiter keeps holding in the right order.
//
// With NDEBUG nothing is checked and a wait makes the same calls as std::condition_variable.
// As there, the lock must be held and concurrent waiters must all use the same mutex.

#ifndef SYNC_BENCH_RANKED_CONDITION_VARIABLE_HPP
#define SYNC_BENCH_RANKED_CONDITION_VARIABLE_HPP

#include "ranked_mutex.hpp"

#include <chrono>
#include <condition_variable>

namespace sync_bench {

class ranked_condition_variable {
    using Lock = std::unique_lock<ranked_mutex>;

    // Lends the std::mutex inside the caller's ranked_mutex to one native wait. The caller's
    // Lock owns it again afterwards, so it is released from here, never unlocked. It stays in
    // the thread's held list throughout: only this thread reads that list, and it is asleep.
    struct Lent {
        std::unique_lock<std::mutex> native;
        explicit Lent(Lock& lock) : native(checked(lock)._m, std::adopt_lock) {}
        ~Lent() { native.release(); }
    };

    static ranked_mutex& checked(Lock& lock) {
#ifndef NDEBUG
        if (!lock.owns_lock()) {
            std::fprintf(stderr, "ranked_condition_variable: waiting without holding the mutex\n");
            std::abort();
        }
        lock.mutex()->check_rank(/*waiting=*/true);
#endif
        return *lock.mutex();
    }

    std::condition_variable cv_;

public:
    void notify_one() noexcept { cv_.notify_one(); }
    void notify_all() noexcept { cv_.notify_all(); }

    void wait(Lock& lock) {
        Lent lent(lock);
        cv_.wait(lent.native);
    }

    template <class Predicate>
    void wait(Lock& lock, Predicate ready) {
        while (!ready()) wait(lock);
    }

    template <class Clock, class Duration>
    std::cv_status wait_until(Lock& lock, const std::chrono::time_point<Clock, Duration>& deadline) {
        Lent lent(lock);
        return cv_.wait_until(lent.native, deadline);
    }

    template <class Clock, class Duration, class Predicate>
    bool wait_until(Lock& lock, const std::chrono::time_point<Clock, Duration>& deadline, Predicate ready) {
        while (!ready())
            if (wait_until(lock, deadline) == std::cv_status::timeout) return ready();
        return true;
    }

    template <class Rep, class Period>
    std::cv_status wait_for(Lock& lock, const std::chrono::duration<Rep, Period>& timeout) {
        Lent lent(lock);
        return cv_.wait_for(lent.native, timeout);
    }

    template <class Rep, class Period, class Predicate>
    bool wait_for(Lock& lock, const std::chrono::duration<Rep, Period>& timeout, Predicate ready) {
        return wait_until(lock, std::chrono::steady_clock::now() + timeout, ready);
    }
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_RANKED_CONDITION_VARIABLE_HPP
