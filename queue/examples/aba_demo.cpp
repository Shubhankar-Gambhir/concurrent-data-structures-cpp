// aba_demo.cpp -- a reproducible ABA failure in a textbook Treiber stack.
// Build: make aba-demo
// Run:   ./build/aba_demo
//
// TwoLockQueueLFPool replaces the free-list mutex with a lock-free Treiber stack, written
// exactly the way every reference writes it. It is memory-safe in the sense that it never
// touches freed memory -- nodes are only deleted in the destructor -- but it is not
// correct: it loses and duplicates items under load.
//
// This program does not assert. It counts. For each producer/consumer mix it runs the
// queue TRIALS times and reports how often the MPMC invariant (every pushed item is
// popped exactly once) was violated, plus how many items went missing on average.
//
// The interesting output is not "it fails" -- it is WHICH mixes fail. See the queue post
// for the analysis; the short version is that ABA needs a node to return to the top of the
// stack inside another thread's compare-exchange window, and the mixes that keep the free
// list shallow are the mixes that make that likely.

#include "queue.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <thread>
#include <vector>

using namespace sync_bench;

using Clock = std::chrono::steady_clock;
static constexpr auto TIMEOUT = std::chrono::seconds(10);

static constexpr int     TRIALS = 20;
static constexpr int64_t K      = 100'000;   // items per producer

struct Mix { int producers; int consumers; };
static constexpr Mix MIXES[] = {
    {1, 1}, {4, 4}, {8, 8},      // balanced
    {1, 8}, {1, 15},             // fan-out: one thread owns getNode()
    {8, 1}, {15, 1},             // fan-in:  one thread owns freeNode()
};

// One trial. Returns the number of items that went missing (0 == invariant held).
//
// Consumers exit on the producers_done handshake rather than on a wall-clock deadline:
// a corrupted run loses items, so waiting for `consumed == total` would always burn the
// full timeout and make this program unusably slow. Draining until push-side completion
// plus an empty queue is both faster and a fairer measure of what was actually lost.
static int64_t run_trial(int producers, int consumers) {
    TwoLockQueueLFPool<int64_t> q;
    const int64_t total = static_cast<int64_t>(producers) * K;
    const auto deadline = Clock::now() + TIMEOUT;

    std::atomic<int64_t> consumed{0};
    std::atomic<bool>    producers_done{false};

    std::vector<std::thread> cons, prod;
    for (int c = 0; c < consumers; ++c) {
        cons.emplace_back([&] {
            int64_t local = 0;
            for (;;) {
                int64_t x;
                if (q.pop(x)) ++local;
                else if (producers_done.load(std::memory_order_acquire)) break;
            }
            consumed.fetch_add(local, std::memory_order_relaxed);
        });
    }
    for (int p = 0; p < producers; ++p) {
        prod.emplace_back([&] {
            for (int64_t i = 1; i <= K; ++i)
                while (!q.push(i)) { if (Clock::now() > deadline) return; }
        });
    }

    for (auto& t : prod) t.join();
    producers_done.store(true, std::memory_order_release);
    for (auto& t : cons) t.join();

    // ABA can both lose nodes and hand the same node out twice, so the count can land on
    // either side of `total`. Report the magnitude of the deviation.
    const int64_t dev = total - consumed.load();
    return dev < 0 ? -dev : dev;
}

int main() {
    std::printf("Treiber-stack ABA reproducer: %d trials per mix, %ld items per producer\n\n",
                TRIALS, static_cast<long>(K));
    std::printf("  %10s  %10s  %14s  %14s\n",
                "P x C", "corrupted", "worst deviation", "mean deviation");

    int total_corrupted = 0;
    for (Mix m : MIXES) {
        int     corrupted = 0;
        int64_t worst     = 0;
        int64_t sum_lost  = 0;

        for (int t = 0; t < TRIALS; ++t) {
            int64_t lost = run_trial(m.producers, m.consumers);
            if (lost != 0) {
                ++corrupted;
                sum_lost += lost;
                if (lost > worst) worst = lost;
            }
        }
        total_corrupted += corrupted;

        char pc[16], frac[16];
        std::snprintf(pc, sizeof(pc), "%dP x %dC", m.producers, m.consumers);
        std::snprintf(frac, sizeof(frac), "%d/%d", corrupted, TRIALS);
        std::printf("  %10s  %10s  %14ld  %14.0f\n",
                    pc, frac, static_cast<long>(worst),
                    corrupted ? static_cast<double>(sum_lost) / corrupted : 0.0);
    }

    std::printf("\n%d of %d trials corrupted.\n",
                total_corrupted, TRIALS * static_cast<int>(sizeof(MIXES) / sizeof(MIXES[0])));
    std::printf("This program is expected to report failures. It exits 0 regardless --\n"
                "it is a demonstration, not a test.\n");
    return 0;
}