// bench_wait.cpp -- what ranked_condition_variable costs, and which layer the cost comes from.
//
// Variants:
//   native      std::mutex   + std::condition_variable         (the baseline)
//   any         std::mutex   + std::condition_variable_any
//   any_ranked  ranked_mutex + std::condition_variable_any     (check on reacquisition only)
//   ranked_cv   ranked_mutex + ranked_condition_variable       (native, checked before the wait)
// Case lock has no condition variable; its variants are std and ranked.
//
// Cases (one operation = one iteration):
//   lock     lock/unlock one mutex
//   ready    wait() with a predicate that is already true: the mutex is never released
//   timeout  wait_until() a deadline before 1970: releases and reacquires the mutex without
//            sleeping. glibc skips FUTEX_WAIT for a negative tv_sec, but with glibc 2.28 one
//            system call per operation remains: a wait relocks its mutex marked contended, so
//            the next unlock makes a FUTEX_WAKE call. (glibc 2.35 avoids that call while the
//            process has a single thread, so this case is much faster there.)
//   notify   notify_one() with nobody waiting
//   handoff  two pinned threads take turns; ns are per one-way handoff, sleep and wake-up
//            included
// --depth N holds N other mutexes, all ranked above the one used, for the whole timed loop
// (in handoff each thread holds its own N).
//
// Run one configuration per process and repeat the process (scripts/run_wait.sh does both).
// Runs inside a process agree to about 0.1%, which says nothing about code placement: in a
// release build any and any_ranked are the same instructions, so any gap between them is noise.
//
// Run:    build/bench_wait_<build> --case C --variant V [--depth N] [--iters K] [--runs R]
//         [--cpus A,B]
// Output: CSV, one row: case,variant,depth,median_ns,min_ns,max_ns,blocks,status
//         blocks = waits that found the predicate false, per handoff (1.00 when every handoff
//         had to wait; 0 for the other cases). status is BAD if a timeout did not time out.

#include "../ranked_condition_variable.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

#include <pthread.h>
#include <sched.h>

using namespace sync_bench;
using Clock = std::chrono::steady_clock;

struct Native    { using Mutex = std::mutex;   using Cv = std::condition_variable; };
struct Any       { using Mutex = std::mutex;   using Cv = std::condition_variable_any; };
struct AnyRanked { using Mutex = ranked_mutex; using Cv = std::condition_variable_any; };
struct RankedCv  { using Mutex = ranked_mutex; using Cv = ranked_condition_variable; };

struct Sample { double ns; double blocks; bool ok; };

static constexpr int kMaxDepth = 15;    // ranked_mutex records at most 16 held locks
static int g_cpus[2] = {0, 2};

static void pin(int cpu) {
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    if (pthread_setaffinity_np(pthread_self(), sizeof set, &set) != 0) {
        std::fprintf(stderr, "cannot pin to CPU %d\n", cpu);
        std::exit(2);
    }
}

template <class M>
static M make_mutex(int rank) {
    if constexpr (std::is_same_v<M, ranked_mutex>) return M(rank, "bench");
    else return M();
}

// Holds `depth` mutexes, ranks 100, 99, ..., for its lifetime.
template <class M>
class Outer {
    std::deque<M> held_;
public:
    explicit Outer(int depth) {
        for (int i = 0; i < depth; ++i) {
            if constexpr (std::is_same_v<M, ranked_mutex>) held_.emplace_back(100 - i, "outer");
            else held_.emplace_back();
            held_.back().lock();
        }
    }
    ~Outer() { for (auto it = held_.rbegin(); it != held_.rend(); ++it) it->unlock(); }
};

template <class Op>
static double ns_per_op(long iters, Op op) {
    auto t0 = Clock::now();
    for (long i = 0; i < iters; ++i) op();
    return std::chrono::duration<double, std::nano>(Clock::now() - t0).count() / static_cast<double>(iters);
}

// The condition-variable operations are called out of line: inlined, the larger ones pushed
// the loop counter out of its register, which cost more than the operation being timed.
template <class Op>
[[gnu::noinline]] static void call(Op& op) { op(); }

template <class M>
static Sample run_lock(int depth, long iters) {
    Outer<M> outer(depth);
    M m = make_mutex<M>(10);
    long x = 0;
    double ns = ns_per_op(iters, [&] { m.lock(); ++x; m.unlock(); });
    asm volatile("" : : "r"(x));
    return {ns, 0, true};
}

template <class V>
static Sample run_ready(int depth, long iters) {
    Outer<typename V::Mutex> outer(depth);
    auto m = make_mutex<typename V::Mutex>(10);
    typename V::Cv cv;
    std::unique_lock lock(m);
    volatile bool ready = true;
    auto op = [&] { cv.wait(lock, [&] { return bool(ready); }); };
    return {ns_per_op(iters, [&] { call(op); }), 0, true};
}

template <class V>
static Sample run_timeout(int depth, long iters) {
    Outer<typename V::Mutex> outer(depth);
    auto m = make_mutex<typename V::Mutex>(10);
    typename V::Cv cv;
    std::unique_lock lock(m);
    const std::chrono::system_clock::time_point before_1970{std::chrono::seconds(-1)};
    long timeouts = 0;
    auto op = [&] { timeouts += cv.wait_until(lock, before_1970) == std::cv_status::timeout; };
    double ns = ns_per_op(iters, [&] { call(op); });
    return {ns, 0, timeouts == iters && lock.owns_lock()};
}

template <class V>
static Sample run_notify(int, long iters) {
    typename V::Cv cv;
    auto op = [&] { cv.notify_one(); };
    return {ns_per_op(iters, [&] { call(op); }), 0, true};
}

template <class V>
static Sample run_handoff(int depth, long iters) {
    auto m = make_mutex<typename V::Mutex>(10);
    typename V::Cv cv;
    int turn = 0;                       // protected by m
    const long warmup = iters / 10;
    long blocks[2] = {0, 0};
    double ns = 0;
    auto player = [&](int id) {
        pin(g_cpus[id]);
        Outer<typename V::Mutex> outer(depth);
        long blocked = 0;
        Clock::time_point t0;
        for (long i = 0; i < warmup + iters; ++i) {
            if (i == warmup) { blocked = 0; t0 = Clock::now(); }
            {
                std::unique_lock lock(m);
                cv.wait(lock, [&] {
                    if (turn == id) return true;
                    ++blocked;
                    return false;
                });
                turn = 1 - id;
            }
            cv.notify_one();
        }
        if (id == 0)
            ns = std::chrono::duration<double, std::nano>(Clock::now() - t0).count()
               / (2.0 * static_cast<double>(iters));
        blocks[id] = blocked;
    };
    std::thread other(player, 1);
    std::thread(player, 0).join();
    other.join();
    return {ns, static_cast<double>(blocks[0] + blocks[1]) / (2.0 * static_cast<double>(iters)), true};
}

using Bench = Sample (*)(int depth, long iters);

template <class V>
static Bench find(const std::string& c) {
    if (c == "ready")   return run_ready<V>;
    if (c == "timeout") return run_timeout<V>;
    if (c == "notify")  return run_notify<V>;
    if (c == "handoff") return run_handoff<V>;
    return nullptr;
}

static Bench find(const std::string& c, const std::string& v) {
    if (c == "lock") return v == "std" ? run_lock<std::mutex> : v == "ranked" ? run_lock<ranked_mutex> : nullptr;
    if (v == "native")     return find<Native>(c);
    if (v == "any")        return find<Any>(c);
    if (v == "any_ranked") return find<AnyRanked>(c);
    if (v == "ranked_cv")  return find<RankedCv>(c);
    return nullptr;
}

int main(int argc, char** argv) {
    std::string c, v;
    int depth = 0, runs = 3;
    long iters = 0;
    for (int i = 1; i < argc; i += 2) {
        const char* val = i + 1 < argc ? argv[i + 1] : "";
        if      (!std::strcmp(argv[i], "--case"))    c = val;
        else if (!std::strcmp(argv[i], "--variant")) v = val;
        else if (!std::strcmp(argv[i], "--depth"))   depth = std::atoi(val);
        else if (!std::strcmp(argv[i], "--iters"))   iters = std::strtol(val, nullptr, 10);
        else if (!std::strcmp(argv[i], "--runs"))    runs = std::atoi(val);
        else if (!std::strcmp(argv[i], "--cpus")
                 && std::sscanf(val, "%d,%d", &g_cpus[0], &g_cpus[1]) == 2) {}
        else { std::fprintf(stderr, "bad option %s %s\n", argv[i], val); return 2; }
    }
    if (iters == 0) iters = c == "timeout" ? 300'000 : c == "handoff" ? 50'000 : 5'000'000;
    const Bench bench = find(c, v);
    if (!bench || depth < 0 || depth > kMaxDepth || iters < 10 || runs < 1) {
        std::fprintf(stderr, "bad configuration: case '%s', variant '%s', depth %d (0-%d), iters %ld, runs %d\n",
                     c.c_str(), v.c_str(), depth, kMaxDepth, iters, runs);
        return 2;
    }

    pin(g_cpus[0]);
    bench(depth, iters / 10);           // warmup
    std::vector<double> ns, blocks;
    bool ok = true;
    for (int r = 0; r < runs; ++r) {
        Sample s = bench(depth, iters);
        ns.push_back(s.ns);
        blocks.push_back(s.blocks);
        ok = ok && s.ok;
    }
    auto median = [](std::vector<double>& x) {
        std::sort(x.begin(), x.end());
        return 0.5 * x[(x.size() - 1) / 2] + 0.5 * x[x.size() / 2];
    };
    const double med = median(ns);
    std::printf("case,variant,depth,median_ns,min_ns,max_ns,blocks,status\n%s,%s,%d,%.3f,%.3f,%.3f,%.3f,%s\n",
                c.c_str(), v.c_str(), depth, med, ns.front(), ns.back(), median(blocks), ok ? "OK" : "BAD");
    return ok ? 0 : 1;
}
