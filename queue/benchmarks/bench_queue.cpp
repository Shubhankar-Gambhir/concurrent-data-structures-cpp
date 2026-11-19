// bench_queue.cpp -- multi-producer / multi-consumer throughput benchmark.
//
// Measures ns/item across producer/consumer thread mixes for each queue variant and
// payload. Correctness is already proven by test_queue.cpp; this is about throughput.
// Build: make bench-queue
// Run:   ./build/bench_queue --payload {int64|array|string|string-move} [--n N]
//                            [--variant NAME] [--mix PxC] [--iters K] [--runs R]
//   --n        payload size in bytes (array, string); one of 8 64 256 512 1024 2048 4096
//   --variant  MutexQueue MutexLinkedQueue TwoLockQueue TwoLockQueueDeferred
//              LockFreeRing1024 (default: all five)
//   --mix      e.g. 15x1 (default: all nine)
//   --mutex    std (default) | ranked: ranked runs MutexQueue and TwoLockQueue over
//              locking/ranked_mutex (checked unless built with NDEBUG) and reports them
//              as MutexQueueRanked / TwoLockQueueRanked; other variants are rejected
//   string-move = std::string payload pushed with push(T&&) instead of push(const T&)
//
// Output: CSV on stdout, one row per (variant, mix):
//   variant,payload,n,push,producers,consumers,median_ns,min_ns,max_ns,status
// status is FAIL if any run broke the count/checksum invariant; the exit code is then 1.

#include "../examples/queue.hpp"
#include "../../locking/ranked_mutex.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

using namespace sync_bench;

using Clock = std::chrono::steady_clock;

// Producer/consumer mixes: balanced (P == C) plus skewed (fan-in / fan-out).
struct Mix { int producers; int consumers; };
static constexpr Mix MIXES[] = {
    {1, 1}, {2, 2}, {4, 4}, {8, 8}, {16, 16},   // balanced
    {1, 8}, {8, 1}, {1, 15}, {15, 1},            // skewed
};

struct Options {
    std::string payload;          // int64 | array | string | string-move
    size_t      n = 0;            // payload bytes (array, string)
    std::string variant;          // empty = all; "...Ranked" internally with --mutex ranked
    std::string mutex = "std";    // std | ranked
    int         producers = 0;    // 0 = all mixes
    int         consumers = 0;
    long        iters = 1'000'000L;   // items each producer pushes
    int         runs = 5;
};

template <typename T> using Ring1024 = LockFreeRing<T, 1024>;
template <typename T> using MutexQueueRanked = MutexQueue<T, ranked_mutex>;
template <typename T> using TwoLockQueueRanked = TwoLockQueue<T, ranked_mutex>;

// Pin the calling thread to logical core `cpu` (Linux); no-op on macOS.
void pin_thread([[maybe_unused]] int cpu) {
#ifdef __linux__
    if ((unsigned) cpu >= std::thread::hardware_concurrency()) return;
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(cpu, &cpuset);
    pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpuset);
#endif
}

// Spawn a std::thread pinned to logical core `core`, then run `fn`.
// `core` and `fn` are captured BY VALUE so each thread gets its own distinct core
// index (no reference to a mutating loop counter -- avoids the classic capture bug).
// In bench_one, hand out core indices 0,1,2,... one per producer then per consumer,
// so every thread lands on its own core.
template <typename Fn>
std::thread spawn_on(int core, Fn fn) {
    return std::thread([core, fn = std::move(fn)]() mutable {
        pin_thread(core);
        fn();
    });
}

// Run one timed trial: `producers` threads each push `iters` items; `consumers`
// threads drain until every item is consumed. Return elapsed seconds for the timed
// region, or a negative value if the count/checksum invariant failed.
//
// Payload handling keeps the harness's own per-item work constant across n:
//   - int64_t / Bytes<N>: one producer-local payload, only its sequence bytes change.
//   - std::string: a fresh string per item (a real producer builds its message either
//     way), then push(item) or push(std::move(item)) depending on Move.
//   - consumers pass &x through an empty asm with a "memory" clobber, so the compiler
//     must assume all n bytes of the popped value are read, without reading them.
template <typename Queue, typename T, bool Move>
double bench_one(int producers, int consumers, long iters, size_t n) {
    static_assert(!Move || std::is_same_v<T, std::string>, "push(T&&) runs are string-only");
    auto q = std::make_unique<Queue>();   // heap: a 4 KB-payload ring is ~4 MB
    const int64_t total = static_cast<int64_t>(producers) * iters;

    std::atomic<int>     ready{0};
    std::atomic<bool>    go{false};
    std::atomic<bool>    producers_done{false};
    std::atomic<int64_t> consumed_count{0};   // written once per consumer, at exit
    std::atomic<int64_t> consumed_sum{0};     // ditto -- cold path, plain atomic is right

    auto producer = [&] {
        ready.fetch_add(1, std::memory_order_release);
        while (!go.load(std::memory_order_acquire)) {}
        if constexpr (std::is_same_v<T, std::string>) {
            for (long i = 1; i <= iters; ++i) {
                T item = Payload<T>::make(i, n);
                if constexpr (Move) { while (!q->push(std::move(item))) {} }   // moves only on success
                else                { while (!q->push(item)) {} }
            }
        } else {
            T item = Payload<T>::make(0, n);
            for (long i = 1; i <= iters; ++i) {
                Payload<T>::stamp(item, i);
                while (!q->push(item)) {}         // retry (only ever spins for bounded variants)
            }
        }
    };

    auto consumer = [&] {
        ready.fetch_add(1, std::memory_order_release);
        while (!go.load(std::memory_order_acquire)) {}
        int64_t local_count = 0, local_sum = 0;
        T x{};
        for (;;) {
            if (q->pop(x)) {                                                  // got one
                asm volatile("" : : "r"(&x) : "memory");                      // x is "read"
                ++local_count;
                local_sum += Payload<T>::seq(x);
            }
            else if (producers_done.load(std::memory_order_acquire)) break;  // empty + no more coming
        }
        consumed_count.fetch_add(local_count, std::memory_order_relaxed);
        consumed_sum.fetch_add(local_sum,     std::memory_order_relaxed);
    };

    std::vector<std::thread> cons, prod;
    int core = 0;
    for (int c = 0; c < consumers; ++c) cons.push_back(spawn_on(core++, consumer));
    for (int p = 0; p < producers; ++p) prod.push_back(spawn_on(core++, producer));

    while (ready.load(std::memory_order_acquire) < producers + consumers) {}  // all pinned + ready
    auto start = Clock::now();
    go.store(true, std::memory_order_release);                                // release together

    for (auto& t : prod) t.join();                          // all items pushed
    producers_done.store(true, std::memory_order_release);  // tell consumers nothing more is coming
    for (auto& t : cons) t.join();                          // consumers drain the rest and exit
    auto end = Clock::now();

    const int64_t expected_sum = static_cast<int64_t>(producers) * (iters * (iters + 1) / 2);
    if (consumed_count.load() != total || consumed_sum.load() != expected_sum)
        return -1.0;                                         // invariant failed
    return std::chrono::duration<double>(end - start).count();
}

static const char* payload_name(const Options& o) {
    return o.payload == "string-move" ? "string" : o.payload.c_str();
}

// One variant across the selected mixes: warmup, `runs` timed trials, median/min/max
// ns per item. Returns false if any trial failed.
template <template <typename> class Q, typename T, bool Move>
bool run_variant(const char* name, const Options& o) {
    if (!o.variant.empty() && o.variant != name) return true;
    bool all_ok = true;
    for (Mix m : MIXES) {
        if (o.producers != 0 && (m.producers != o.producers || m.consumers != o.consumers))
            continue;
        bool ok = bench_one<Q<T>, T, Move>(m.producers, m.consumers, o.iters, o.n) >= 0.0;  // warmup

        const double items = static_cast<double>(m.producers) * o.iters;
        std::vector<double> ns;
        for (int r = 0; r < o.runs; r++) {
            double secs = bench_one<Q<T>, T, Move>(m.producers, m.consumers, o.iters, o.n);
            if (secs < 0.0) ok = false;
            ns.push_back(secs * 1e9 / items);
        }
        std::printf("%s,%s,%zu,%s,%d,%d,", name, payload_name(o),
                    std::is_same_v<T, int64_t> ? sizeof(int64_t) : o.n,
                    Move ? "move" : "copy", m.producers, m.consumers);
        if (ok) {
            std::sort(ns.begin(), ns.end());
            const size_t k = ns.size();
            const double med = 0.5 * ns[(k - 1) / 2] + 0.5 * ns[k / 2];
            std::printf("%.2f,%.2f,%.2f,OK\n", med, ns.front(), ns.back());
        } else {
            std::printf("nan,nan,nan,FAIL\n");     // never report a broken run as a time
        }
        std::fflush(stdout);
        all_ok = all_ok && ok;
    }
    return all_ok;
}

template <typename T, bool Move>
bool run_payload(const Options& o) {
    bool ok = true;
    if (o.mutex == "ranked") {
        ok = run_variant<MutexQueueRanked, T, Move>  ("MutexQueueRanked", o)   && ok;
        ok = run_variant<TwoLockQueueRanked, T, Move>("TwoLockQueueRanked", o) && ok;
        return ok;
    }
    ok = run_variant<MutexQueue, T, Move>          ("MutexQueue", o)           && ok;
    ok = run_variant<MutexLinkedQueue, T, Move>    ("MutexLinkedQueue", o)     && ok;
    ok = run_variant<TwoLockQueue, T, Move>        ("TwoLockQueue", o)         && ok;
    ok = run_variant<TwoLockQueueDeferred, T, Move>("TwoLockQueueDeferred", o) && ok;
    ok = run_variant<Ring1024, T, Move>            ("LockFreeRing1024", o)     && ok;
    return ok;
}

// Runtime --n to a compile-time Bytes<N>.
static bool run_array(const Options& o) {
    switch (o.n) {
        case 8:    return run_payload<Bytes<8>, false>(o);
        case 64:   return run_payload<Bytes<64>, false>(o);
        case 256:  return run_payload<Bytes<256>, false>(o);
        case 512:  return run_payload<Bytes<512>, false>(o);
        case 1024: return run_payload<Bytes<1024>, false>(o);
        case 2048: return run_payload<Bytes<2048>, false>(o);
        case 4096: return run_payload<Bytes<4096>, false>(o);
    }
    return false;
}

[[noreturn]] static void usage(const char* msg) {
    std::fprintf(stderr, "bench_queue: %s\n"
        "usage: bench_queue --payload {int64|array|string|string-move} [--n N]\n"
        "                   [--variant NAME] [--mix PxC] [--iters K] [--runs R]\n"
        "                   [--mutex std|ranked]\n", msg);
    std::exit(2);
}

static Options parse(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        const char* a = argv[i];
        if (i + 1 >= argc) usage("missing value");
        const char* v = argv[++i];
        if      (!std::strcmp(a, "--payload")) o.payload = v;
        else if (!std::strcmp(a, "--n"))       o.n = std::strtoul(v, nullptr, 10);
        else if (!std::strcmp(a, "--variant")) o.variant = v;
        else if (!std::strcmp(a, "--mutex"))   o.mutex = v;
        else if (!std::strcmp(a, "--iters"))   o.iters = std::strtol(v, nullptr, 10);
        else if (!std::strcmp(a, "--runs"))    o.runs = std::atoi(v);
        else if (!std::strcmp(a, "--mix")) {
            if (std::sscanf(v, "%dx%d", &o.producers, &o.consumers) != 2) usage("bad --mix");
        }
        else usage("unknown option");
    }
    static const char* const variants[] = {"MutexQueue", "MutexLinkedQueue", "TwoLockQueue",
                                           "TwoLockQueueDeferred", "LockFreeRing1024"};
    if (!o.variant.empty() && std::none_of(std::begin(variants), std::end(variants),
            [&](const char* n) { return o.variant == n; }))
        usage("unknown --variant");
    if (o.mutex == "ranked") {
        if (!o.variant.empty() && o.variant != "MutexQueue" && o.variant != "TwoLockQueue")
            usage("--mutex ranked supports only --variant MutexQueue or TwoLockQueue");
        if (!o.variant.empty()) o.variant += "Ranked";     // matches the reported name
    } else if (o.mutex != "std") {
        usage("--mutex must be std or ranked");
    }
    if (o.producers != 0 && std::none_of(std::begin(MIXES), std::end(MIXES),
            [&](Mix m) { return m.producers == o.producers && m.consumers == o.consumers; }))
        usage("--mix is not one of the nine mixes");
    if (o.payload == "int64") o.n = sizeof(int64_t);
    else if (o.payload == "array" || o.payload == "string" || o.payload == "string-move") {
        static const size_t sizes[] = {8, 64, 256, 512, 1024, 2048, 4096};
        if (std::find(std::begin(sizes), std::end(sizes), o.n) == std::end(sizes))
            usage("--n must be one of 8 64 256 512 1024 2048 4096");
    }
    else usage("--payload is required");
    if (o.iters < 1 || o.runs < 1) usage("--iters and --runs must be positive");
    return o;
}

int main(int argc, char** argv) {
    const Options o = parse(argc, argv);
    std::printf("variant,payload,n,push,producers,consumers,median_ns,min_ns,max_ns,status\n");

    bool ok;
    if      (o.payload == "int64")       ok = run_payload<int64_t, false>(o);
    else if (o.payload == "array")       ok = run_array(o);
    else if (o.payload == "string")      ok = run_payload<std::string, false>(o);
    else                                 ok = run_payload<std::string, true>(o);
    return ok ? 0 : 1;
}
