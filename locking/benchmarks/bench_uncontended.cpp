// bench_uncontended.cpp -- what one uncontended lock/unlock pair costs with std::mutex and
// with ranked_mutex, on one pinned thread. The queue harness cannot resolve the rank
// check's cost (code-placement effects there are larger than the check), so this measures
// it directly. Build with and without NDEBUG to compare release, checked and debug builds
// (make bench-uncontended-smoke builds all three).
//
// Cases:
//   flat    lock/unlock one mutex while holding nothing else
//   nested  the same, while holding one outer mutex of the same type (for ranked_mutex the
//           check has one held lock to compare against)
//
// Run:    build/bench_uncontended_<build> [--iters K] [--runs R]
// Output: CSV, one row per (case, mutex): case,mutex,median_ns,min_ns,max_ns,status
//         ns are per lock/unlock pair. The two mutex types alternate inside every run, so
//         slow drift on the machine affects both alike.

#include "../ranked_mutex.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <vector>

#ifdef __linux__
#include <pthread.h>
#include <sched.h>
#endif

using namespace sync_bench;
using Clock = std::chrono::steady_clock;

template <typename M>
static double ns_per_pair(M& inner, M* outer, long iters) {
    if (outer) outer->lock();
    long x = 0;
    auto t0 = Clock::now();
    for (long i = 0; i < iters; ++i) {
        inner.lock();
        ++x;
        inner.unlock();
    }
    auto t1 = Clock::now();
    asm volatile("" : : "r"(x));
    if (outer) outer->unlock();
    return std::chrono::duration<double, std::nano>(t1 - t0).count() / static_cast<double>(iters);
}

int main(int argc, char** argv) {
    long iters = 20'000'000L;
    int runs = 7;
    for (int i = 1; i + 1 < argc; i += 2) {
        if      (!std::strcmp(argv[i], "--iters")) iters = std::strtol(argv[i + 1], nullptr, 10);
        else if (!std::strcmp(argv[i], "--runs"))  runs = std::atoi(argv[i + 1]);
        else { std::fprintf(stderr, "usage: %s [--iters K] [--runs R]\n", argv[0]); return 2; }
    }
    if (iters < 1 || runs < 1) { std::fprintf(stderr, "--iters and --runs must be positive\n"); return 2; }
#ifdef __linux__
    cpu_set_t cpus;
    CPU_ZERO(&cpus);
    CPU_SET(0, &cpus);
    pthread_setaffinity_np(pthread_self(), sizeof cpus, &cpus);
#endif

    std::mutex s_inner, s_outer;
    ranked_mutex r_inner{10, "inner"}, r_outer{100, "outer"};
    const char* cases[] = {"flat", "nested"};
    std::vector<double> t[2][2];            // [case][0 = std, 1 = ranked]

    ns_per_pair(s_inner, (std::mutex*)nullptr, iters / 10);    // warmup
    ns_per_pair(r_inner, (ranked_mutex*)nullptr, iters / 10);
    for (int r = 0; r < runs; ++r)
        for (int c = 0; c < 2; ++c) {
            t[c][0].push_back(ns_per_pair(s_inner, c ? &s_outer : nullptr, iters));
            t[c][1].push_back(ns_per_pair(r_inner, c ? &r_outer : nullptr, iters));
        }

    std::printf("case,mutex,median_ns,min_ns,max_ns,status\n");
    for (int c = 0; c < 2; ++c)
        for (int m = 0; m < 2; ++m) {
            auto v = t[c][m];
            std::sort(v.begin(), v.end());
            const size_t k = v.size();
            const double med = 0.5 * v[(k - 1) / 2] + 0.5 * v[k / 2];
            std::printf("%s,%s,%.2f,%.2f,%.2f,OK\n", cases[c], m ? "ranked" : "std", med, v.front(), v.back());
        }
    return 0;
}
