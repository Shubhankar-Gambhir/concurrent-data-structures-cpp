// test_queue.cpp -- correctness smoke test for the concurrent queue variants.
// Build: make test-queue
//
// Proves each variant is FIFO single-threaded and loses/duplicates nothing under
// concurrent multi-producer / multi-consumer load. push/pop are called with retry
// so the same test also works for bounded variants (where push can return false).
//
// A wall-clock deadline guards every spin loop: a broken or deadlocked queue fails
// loudly in a few seconds instead of hanging the test forever.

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

static int g_failures = 0;

// Single-threaded FIFO: push 1..K, then pop K times and check order + values.
template <typename Queue>
void test_fifo(const char* name, int64_t K) {
    Queue q;
    const auto deadline = Clock::now() + TIMEOUT;
    bool ok = true;

    for (int64_t i = 1; i <= K; ++i) {
        while (!q.push(i)) {
            if (Clock::now() > deadline) { ok = false; break; }
        }
        if (!ok) break;
    }
    for (int64_t i = 1; ok && i <= K; ++i) {
        int64_t out = -1;
        if (!q.pop(out) || out != i) { ok = false; break; }
    }
    int64_t extra = 0;
    if (ok && q.pop(extra)) ok = false;  // must be empty now

    if (!ok) ++g_failures;
    std::printf("  [%s] single-thread FIFO of %ld  %s\n",
                name, static_cast<long>(K), ok ? "OK" : "FAIL");
}

// MPMC invariant: P producers each push 1..K; C consumers drain until every item is
// consumed. Total count and total sum must match exactly (catches loss + duplication).
template <typename Queue>
void test_mpmc(const char* name, int producers, int consumers, int64_t K) {
    Queue q;
    const int64_t total = static_cast<int64_t>(producers) * K;
    const int64_t expected_sum = static_cast<int64_t>(producers) * (K * (K + 1) / 2);
    const auto deadline = Clock::now() + TIMEOUT;

    std::atomic<int64_t> consumed{0};
    std::atomic<int64_t> sum{0};

    std::vector<std::thread> pool;
    for (int c = 0; c < consumers; ++c) {
        pool.emplace_back([&] {
            int64_t local = 0;
            while (consumed.load(std::memory_order_acquire) < total) {
                int64_t x;
                if (q.pop(x)) {
                    local += x;
                    consumed.fetch_add(1, std::memory_order_release);
                } else if (Clock::now() > deadline) {
                    break;
                }
            }
            sum.fetch_add(local, std::memory_order_relaxed);
        });
    }
    for (int p = 0; p < producers; ++p) {
        pool.emplace_back([&] {
            for (int64_t i = 1; i <= K; ++i) {
                while (!q.push(i)) {
                    if (Clock::now() > deadline) return;
                }
            }
        });
    }
    for (auto& t : pool) t.join();

    const int64_t got_count = consumed.load();
    const int64_t got_sum = sum.load();
    const bool ok = (got_count == total) && (got_sum == expected_sum);
    if (!ok) ++g_failures;
    std::printf("  [%s] %dP x %dC x %ld -> count=%ld/%ld sum=%ld/%ld  %s\n",
                name, producers, consumers, static_cast<long>(K),
                static_cast<long>(got_count), static_cast<long>(total),
                static_cast<long>(got_sum), static_cast<long>(expected_sum),
                ok ? "OK" : "FAIL");
}

int main() {
    std::printf("Single-threaded FIFO:\n");
    test_fifo<MutexQueue<int64_t>>      ("MutexQueue      ", 100'000);
    test_fifo<MutexLinkedQueue<int64_t>>      ("MutexLinkedQueue", 100'000);
    test_fifo<MutexLinkedQueuePooled<int64_t>>("MutexLinkedPooled", 100'000);
    test_fifo<TwoLockQueue<int64_t>>          ("TwoLockQueue    ", 100'000);
    test_fifo<TwoLockQueuePooled<int64_t>>    ("TwoLockPooled   ", 100'000);
    test_fifo<TwoLockQueueSharded<int64_t>>   ("TwoLockSharded  ", 100'000);
    test_fifo<TwoLockQueueLFPoolTagged<int64_t>>("TwoLockLFTagged ", 100'000);
    // LockFreeRing is bounded: with no consumer running, K must stay under Capacity (1024)
    // or push() correctly returns false forever and the deadline guard trips.
    test_fifo<LockFreeRing<int64_t>>          ("LockFreeRing    ", 1'000);

    std::printf("\nMPMC invariant check:\n");
    test_mpmc<MutexQueue<int64_t>>      ("MutexQueue      ", 4, 4, 100'000);
    test_mpmc<MutexQueue<int64_t>>      ("MutexQueue      ", 1, 8, 100'000);
    test_mpmc<MutexQueue<int64_t>>      ("MutexQueue      ", 8, 1, 100'000);
    test_mpmc<MutexLinkedQueue<int64_t>>("MutexLinkedQueue", 4, 4, 100'000);
    test_mpmc<MutexLinkedQueue<int64_t>>("MutexLinkedQueue", 1, 8, 100'000);
    test_mpmc<MutexLinkedQueue<int64_t>>("MutexLinkedQueue", 8, 1, 100'000);
    test_mpmc<MutexLinkedQueuePooled<int64_t>>("MutexLinkedPooled", 4, 4, 100'000);
    test_mpmc<MutexLinkedQueuePooled<int64_t>>("MutexLinkedPooled", 1, 8, 100'000);
    test_mpmc<MutexLinkedQueuePooled<int64_t>>("MutexLinkedPooled", 8, 1, 100'000);
    test_mpmc<TwoLockQueue<int64_t>>    ("TwoLockQueue    ", 4, 4, 100'000);
    test_mpmc<TwoLockQueue<int64_t>>    ("TwoLockQueue    ", 1, 8, 100'000);
    test_mpmc<TwoLockQueue<int64_t>>    ("TwoLockQueue    ", 8, 1, 100'000);
    test_mpmc<TwoLockQueuePooled<int64_t>>("TwoLockPooled   ", 4, 4, 100'000);
    test_mpmc<TwoLockQueuePooled<int64_t>>("TwoLockPooled   ", 1, 8, 100'000);
    test_mpmc<TwoLockQueuePooled<int64_t>>("TwoLockPooled   ", 8, 1, 100'000);
    test_mpmc<TwoLockQueueSharded<int64_t>>("TwoLockSharded  ", 4, 4, 100'000);
    test_mpmc<TwoLockQueueSharded<int64_t>>("TwoLockSharded  ", 1, 8, 100'000);
    test_mpmc<TwoLockQueueSharded<int64_t>>("TwoLockSharded  ", 8, 1, 100'000);
    test_mpmc<TwoLockQueueLFPoolTagged<int64_t>>("TwoLockLFTagged ", 4, 4, 100'000);
    test_mpmc<TwoLockQueueLFPoolTagged<int64_t>>("TwoLockLFTagged ", 1, 8, 100'000);
    test_mpmc<TwoLockQueueLFPoolTagged<int64_t>>("TwoLockLFTagged ", 8, 1, 100'000);
    test_mpmc<LockFreeRing<int64_t>>       ("LockFreeRing    ", 4, 4, 100'000);
    test_mpmc<LockFreeRing<int64_t>>       ("LockFreeRing    ", 1, 8, 100'000);
    test_mpmc<LockFreeRing<int64_t>>       ("LockFreeRing    ", 8, 1, 100'000);

    std::printf("\n%s (%d failure%s)\n",
                g_failures == 0 ? "ALL PASS" : "FAILURES PRESENT",
                g_failures, g_failures == 1 ? "" : "s");
    return g_failures == 0 ? 0 : 1;
}
