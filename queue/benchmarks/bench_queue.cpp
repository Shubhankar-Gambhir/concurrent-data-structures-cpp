// bench_queue.cpp -- multi-producer / multi-consumer throughput benchmark.
//
// Measures items/sec across producer/consumer thread mixes for each queue variant.
// Correctness is already proven by test_queue.cpp; this is about throughput.
// Build: make bench-queue
// Run:   ./build/bench_queue

#include "../examples/queue.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <thread>
#include <vector>
#include <algorithm>

using namespace sync_bench;

using Clock = std::chrono::steady_clock;

static constexpr long ITERS_PER_PRODUCER = 1'000'000L;   // items each producer pushes
static constexpr int  RUNS               = 5;

// Producer/consumer mixes: balanced (P == C) plus skewed (fan-in / fan-out).
struct Mix { int producers; int consumers; };
static constexpr Mix MIXES[] = {
    {1, 1}, {2, 2}, {4, 4}, {8, 8}, {16, 16},   // balanced
    {1, 8}, {8, 1}, {1, 15}, {15, 1},            // skewed
};

static volatile int64_t sink;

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
// threads drain until every item is consumed. Return elapsed seconds for the
// timed region.
//
// Requirements (mirror test_queue.cpp's MPMC pattern + bench_counter.cpp's timing):
//   - pin each thread to a distinct core (thread index -> core index)
//   - synchronized start: all threads ready, then release together, then start the clock
//   - producers: push 1..iters with retry on false; consumers: pop until total consumed
//   - consume popped values into `sink` to defeat elision
//   - post-run invariant: total consumed == producers * iters (return 0.0 on mismatch)
//   - guard the consumer/producer spin loops with a deadline so a bug fails fast
template <typename Queue>
double bench_one(int producers, int consumers, long iters) {
    Queue q;
    const int64_t total = static_cast<int64_t>(producers) * iters;

    std::atomic<int>     ready{0};
    std::atomic<bool>    go{false};
    std::atomic<bool>    producers_done{false};
    std::atomic<int64_t> consumed_count{0};   // written once per consumer, at exit
    std::atomic<int64_t> consumed_sum{0};     // ditto -- cold path, plain atomic is right

    auto producer = [&] {
        ready.fetch_add(1, std::memory_order_release);
        while (!go.load(std::memory_order_acquire)) {}
        for (long i = 1; i <= iters; ++i)
            while (!q.push(i)) {}             // retry (only ever spins for bounded variants)
    };

    auto consumer = [&] {
        ready.fetch_add(1, std::memory_order_release);
        while (!go.load(std::memory_order_acquire)) {}
        int64_t local_count = 0, local_sum = 0;
        for (;;) {
            int64_t x;
            if (q.pop(x)) { ++local_count; local_sum += x; }              // got one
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
        return 0.0;                                          // invariant failed
    sink = consumed_sum.load();                              // defeat elision
    return std::chrono::duration<double>(end - start).count();
}

template <typename Queue>
void run_sweep(const char* name) {
    std::printf("\n=== %s ===\n", name);
    std::printf("  %10s  %14s  %14s  %14s  %10s\n",
                "P x C", "median it/s", "min it/s", "max it/s", "ns/item");

    for (Mix m : MIXES) {
        bench_one<Queue>(m.producers, m.consumers, ITERS_PER_PRODUCER);  // warmup

        std::array<double, RUNS> tput;
        const double items = static_cast<double>(m.producers) * ITERS_PER_PRODUCER;
        for (int r = 0; r < RUNS; r++) {
            double secs = bench_one<Queue>(m.producers, m.consumers, ITERS_PER_PRODUCER);
            tput[r] = secs > 0.0 ? items / secs : 0.0;
        }
        std::sort(tput.begin(), tput.end());
        double lo = tput[0], hi = tput[RUNS - 1];
        double med = 0.5 * tput[(RUNS - 1) / 2] + 0.5 * tput[RUNS / 2];
        double ns_item = med > 0.0 ? 1e9 / med : 0.0;

        char pc[16];
        std::snprintf(pc, sizeof(pc), "%dP x %dC", m.producers, m.consumers);
        std::printf("  %10s  %14.0f  %14.0f  %14.0f  %10.2f\n", pc, med, lo, hi, ns_item);
    }
}

int main() {
    std::printf("Queue benchmark: %ld items/producer, %d runs, median reported\n",
                ITERS_PER_PRODUCER, RUNS);

    run_sweep<MutexQueue<int64_t>>("MutexQueue");
    run_sweep<MutexLinkedQueue<int64_t>>("MutexLinkedQueue");
    run_sweep<MutexLinkedQueuePooled<int64_t>>("MutexLinkedQueuePooled");
    run_sweep<TwoLockQueue<int64_t>>("TwoLockQueue");
    run_sweep<TwoLockQueuePooled<int64_t>>("TwoLockQueuePooled");
    run_sweep<TwoLockQueueSharded<int64_t>>("TwoLockQueueSharded");
    run_sweep<TwoLockQueueLFPoolTagged<int64_t>>("TwoLockQueueLFPoolTagged");
    run_sweep<LockFreeRing<int64_t, 1024>>  ("LockFreeRing<1024>");
    run_sweep<LockFreeRing<int64_t, 65536>> ("LockFreeRing<65536>");

    return 0;
}
