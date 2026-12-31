// test_ranked_mutex.cpp -- correctness tests for ranked_mutex in a checked build
// (NDEBUG not defined). Build: make test-locking
//
// Every case runs in a forked child so that an abort, expected or not, cannot take the
// harness down: expect_abort() passes only if the child dies of SIGABRT with the given
// text on stderr, expect_ok() only if it exits 0. A child that hangs (e.g. a self-deadlock
// the check failed to catch) is killed by SIGALRM after 10 s and reported as a failure.
// `--tsan-subset` runs the threaded
// cases in-process instead (fork is not supported under ThreadSanitizer).

#include "../ranked_mutex.hpp"
#include "../ranked_condition_variable.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

using namespace sync_bench;

static int g_failures = 0;

static void report(const char* name, bool ok, const std::string& why = "") {
    if (!ok) ++g_failures;
    std::printf("  [%-26s] %s%s%s\n", name, ok ? "OK" : "FAIL", why.empty() ? "" : "  ", why.c_str());
}

// Run fn in a child with stderr captured; returns {wait status, captured stderr}.
static std::pair<int, std::string> run_child(const std::function<bool()>& fn) {
    int fds[2];
    if (pipe(fds) != 0) { std::perror("pipe"); std::exit(2); }
    pid_t pid = fork();
    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], STDERR_FILENO);
        alarm(10);
        std::_Exit(fn() ? 0 : 1);
    }
    close(fds[1]);
    std::string out;
    char buf[512];
    ssize_t n;
    while ((n = read(fds[0], buf, sizeof buf)) > 0) out.append(buf, static_cast<size_t>(n));
    close(fds[0]);
    int status = 0;
    waitpid(pid, &status, 0);
    return {status, out};
}

static void expect_abort(const char* name, const std::function<void()>& fn, const char* text) {
    auto [status, err] = run_child([&] { fn(); return true; });
    bool aborted = WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
    bool has_text = err.find(text) != std::string::npos;
    std::string why = aborted ? (has_text ? "" : "stderr: " + err)
                    : WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM ? "child hung (killed after 10 s)"
                    : "child did not abort";
    report(name, aborted && has_text, why);
}

static void expect_ok(const char* name, const std::function<bool()>& fn) {
    auto [status, err] = run_child(fn);
    bool ok = WIFEXITED(status) && WEXITSTATUS(status) == 0;
    report(name, ok, ok ? "" : "status " + std::to_string(status) + " stderr: " + err);
}

// --- threaded cases, also run in-process under TSan -------------------------------------

// A waiter holding M (rank 10) through condition_variable_any::wait must come back with a
// consistent held list: afterwards it can lock A (20) then M (10).
static bool cv_any_roundtrip() {
    ranked_mutex m{10, "M"}, a{20, "A"};
    std::condition_variable_any cv;
    bool ready = false, ok = false;
    std::thread waiter([&] {
        {
            std::unique_lock<ranked_mutex> l(m);
            cv.wait(l, [&] { return ready; });
        }
        std::lock_guard la(a);
        std::lock_guard lm(m);
        ok = true;
    });
    {
        std::lock_guard l(m);
        ready = true;
    }
    cv.notify_one();
    waiter.join();
    return ok;
}

// The notifier needs only B and cannot set ready until wait has released B.
static bool wait_on_inner() {
    // Avoid reusing cv_any_roundtrip's stack addresses in TSan's lock-order graph.
    static ranked_mutex a{20, "A"}, b{10, "B"};
    ranked_condition_variable cv;
    bool ready = false;
    std::unique_lock outer(a);
    std::unique_lock inner(b);
    std::thread notifier([&] {
        {
            std::lock_guard l(b);
            ready = true;
        }
        cv.notify_one();
    });
    while (!ready) cv.wait(inner);
    notifier.join();
    return outer.owns_lock() && inner.owns_lock() && ready;
}

// Held lists are per thread: T1 holding B (10) must not stop T2 from locking A (20).
static bool threads_are_independent() {
    ranked_mutex a{20, "A"}, b{10, "B"};
    std::atomic<int> stage{0};
    std::thread t1([&] {
        std::lock_guard lb(b);
        stage = 1;
        while (stage.load() != 2) {}
    });
    std::thread t2([&] {
        while (stage.load() != 1) {}
        { std::lock_guard la(a); }
        stage = 2;
    });
    t1.join();
    t2.join();
    return true;
}

// Eight threads taking A (20) then B (10) in the right order: no aborts, no lost updates.
static bool stress_consistent_order() {
    ranked_mutex a{20, "A"}, b{10, "B"};
    long counter = 0;
    std::vector<std::thread> pool;
    for (int t = 0; t < 8; ++t)
        pool.emplace_back([&] {
            for (int i = 0; i < 100'000; ++i) {
                std::lock_guard la(a);
                std::lock_guard lb(b);
                ++counter;
            }
        });
    for (auto& th : pool) th.join();
    return counter == 800'000;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--tsan-subset") == 0) {
        std::printf("ranked_mutex threaded cases (in-process):\n");
        report("cv_any_roundtrip", cv_any_roundtrip());
        report("wait_on_inner", wait_on_inner());
        report("threads_are_independent", threads_are_independent());
        report("stress_consistent_order", stress_consistent_order());
    } else {
        std::printf("ranked_mutex (checked build):\n");

        expect_ok("correct_order", [] {
            ranked_mutex a{20, "A"}, b{10, "B"};
            a.lock(); b.lock(); b.unlock(); a.unlock();
            return true;
        });
        expect_abort("inverted_order_aborts", [] {
            ranked_mutex a{20, "A"}, b{10, "B"};
            b.lock(); a.lock();
        }, "ranked_mutex: acquiring \"A\" (rank 20) while holding \"B\" (rank 10)");
        expect_abort("equal_rank_aborts", [] {
            ranked_mutex c{10, "C"}, d{10, "D"};
            c.lock(); d.lock();
        }, "acquiring \"D\" (rank 10) while holding \"C\" (rank 10)");
        expect_abort("self_relock_aborts", [] {
            ranked_mutex a{20, "A"};
            a.lock(); a.lock();
        }, "acquiring \"A\" (rank 20) while holding \"A\" (rank 20)");
        expect_abort("unlock_not_held_aborts", [] {
            ranked_mutex a{20, "A"};
            a.unlock();
        }, "ranked_mutex: unlocking \"A\" which this thread does not hold");
        expect_abort("capacity_aborts", [] {
            std::vector<std::unique_ptr<ranked_mutex>> ms;
            for (int r = 100; r >= 84; --r) ms.push_back(std::make_unique<ranked_mutex>(r, "m"));
            for (auto& m : ms) m->lock();   // 16 fit (100..85); the 17th (84) must abort
        }, "ranked_mutex: more than 16 locks held");
        expect_abort("out_of_order_unlock_keeps_B", [] {
            ranked_mutex a{30, "A"}, b{20, "B"};
            a.lock(); b.lock(); a.unlock();
            a.lock();                          // B is still held: 30 is not below 20
        }, "acquiring \"A\" (rank 30) while holding \"B\" (rank 20)");
        expect_ok("out_of_order_unlock_clears", [] {
            ranked_mutex a{30, "A"}, b{20, "B"};
            a.lock(); b.lock(); a.unlock(); b.unlock();
            a.lock(); a.unlock();              // nothing held any more
            return true;
        });
        expect_ok("try_lock_ignores_rank", [] {
            ranked_mutex a{20, "A"}, b{10, "B"};
            b.lock();
            bool got = a.try_lock();
            if (got) a.unlock();
            b.unlock();
            return got;
        });
        expect_abort("try_lock_records_held", [] {
            ranked_mutex a{20, "A"}, c{25, "C"};
            if (!a.try_lock()) std::_Exit(3);
            c.lock();
        }, "acquiring \"C\" (rank 25) while holding \"A\" (rank 20)");
        expect_ok("scoped_lock_any_order", [] {
            ranked_mutex a{20, "A"}, b{10, "B"};
            { std::scoped_lock l(b, a); }
            a.lock(); b.lock(); b.unlock(); a.unlock();
            return true;
        });
        using namespace std::chrono_literals;
        using Clock = std::chrono::steady_clock;
        const char* wait_error = "waiting on \"A\" (rank 20) while holding \"B\" (rank 10)";
        expect_abort("wait_before_sleep", [] {
            ranked_mutex a{20, "A"}, b{10, "B"};
            ranked_condition_variable cv;
            std::unique_lock outer(a);
            std::unique_lock inner(b);
            // Neither thread could make progress if the waiter released A and kept B.
            bool ready = false;
            std::thread notifier([&] {
                std::lock_guard x(a);
                std::lock_guard y(b);
                ready = true;
                cv.notify_all();
            });
            cv.wait(outer, [&] { return ready; });
            notifier.join();
        }, wait_error);
        expect_abort("wait_for_outer", [] {
            ranked_mutex a{20, "A"}, b{10, "B"};
            ranked_condition_variable cv;
            std::unique_lock outer(a);
            std::lock_guard inner(b);
            cv.wait_for(outer, 1ms);
        }, wait_error);
        expect_abort("wait_until_after_try_lock", [] {
            ranked_mutex a{20, "A"}, b{10, "B"};
            ranked_condition_variable cv;
            std::lock_guard inner(b);
            std::unique_lock outer(a, std::try_to_lock);
            if (!outer.owns_lock()) std::_Exit(3);
            cv.wait_until(outer, Clock::now() + 1ms, [] { return false; });
        }, wait_error);
        expect_ok("wait_ready_keeps_outer", [] {
            ranked_mutex a{20, "A"}, b{10, "B"};
            ranked_condition_variable cv;
            std::unique_lock outer(a);
            std::lock_guard inner(b);
            auto ready = [] { return true; };
            cv.wait(outer, ready);
            return cv.wait_for(outer, 1ms, ready) && cv.wait_until(outer, Clock::now(), ready)
                && outer.owns_lock();
        });
        expect_ok("wait_timeout_relocks", [] {
            ranked_mutex a{20, "A"};
            ranked_condition_variable cv;
            std::unique_lock lock(a);
            auto deadline = Clock::now() + 1ms;
            while (cv.wait_until(lock, deadline) != std::cv_status::timeout) {}
            return lock.owns_lock() && !cv.wait_for(lock, 1ms, [] { return false; })
                && lock.owns_lock();
        });
        expect_abort("wait_without_lock", [] {
            ranked_mutex a{20, "A"};
            ranked_condition_variable cv;
            std::unique_lock lock(a, std::defer_lock);
            cv.wait(lock);
        }, "ranked_condition_variable: waiting without holding the mutex");
        // The caller must own the mutex exactly once afterwards, also when a predicate throws
        // after a real wait. A second unlock would go unnoticed, so another thread probes it.
        expect_ok("wait_keeps_lock", [] {
            ranked_mutex a{20, "A"};
            ranked_condition_variable cv;
            std::unique_lock lock(a);
            auto locked = [&] {
                bool got = false;
                std::thread([&] { if ((got = a.try_lock())) a.unlock(); }).join();
                return !got;
            };
            cv.wait_for(lock, 1ms);
            const bool after_wait = locked();
            int calls = 0;
            bool threw = false;
            try {
                cv.wait_for(lock, 1ms, [&] { if (++calls == 2) throw 1; return false; });
            } catch (int) { threw = true; }
            return after_wait && threw && locked() && lock.owns_lock();
        });
        expect_ok("wait_on_inner", wait_on_inner);
        expect_ok("cv_any_roundtrip", cv_any_roundtrip);
        expect_ok("threads_are_independent", threads_are_independent);
        expect_ok("stress_consistent_order", stress_consistent_order);
    }

    std::printf("\n%s (%d failure%s)\n", g_failures == 0 ? "ALL PASS" : "FAILURES PRESENT",
                g_failures, g_failures == 1 ? "" : "s");
    return g_failures == 0 ? 0 : 1;
}
