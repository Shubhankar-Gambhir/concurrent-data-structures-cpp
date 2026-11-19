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
#include "../../locking/ranked_mutex.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace sync_bench;

// The Mutex template parameter must not change the std::mutex queues: same layout as
// before it existed (a mutex then a deque; two mutexes then two node pointers).
namespace layout_before {
struct MutexQueueLayout   { std::mutex m; std::queue<int64_t> q; };
struct TwoLockQueueLayout { std::mutex h, t; Node<int64_t>* head; Node<int64_t>* tail; };
}
static_assert(sizeof(MutexQueue<int64_t>) == sizeof(layout_before::MutexQueueLayout));
static_assert(sizeof(TwoLockQueue<int64_t>) == sizeof(layout_before::TwoLockQueueLayout));

using Clock = std::chrono::steady_clock;
static constexpr auto TIMEOUT = std::chrono::seconds(10);

static int g_failures = 0;

// Push one item, by copy or by move. Retries while the queue is full (bounded
// variants); push(T&&) only moves on success, so retrying with `item` is safe.
template <typename Queue, typename T>
bool push_retry(Queue& q, T& item, bool use_move, Clock::time_point deadline) {
    for (;;) {
        if (use_move ? q.push(std::move(item)) : q.push(item)) return true;
        if (Clock::now() > deadline) return false;
    }
}

// Single-threaded FIFO: push 1..K, then pop K times and check order + values.
// T is the payload type, n its length (strings only); the sequence number rides in
// the payload (see payload.hpp). Queues live on the heap: a 4 KB-payload ring is
// too big for a thread stack.
template <typename Queue, typename T>
void test_fifo(const char* name, int64_t K, size_t n = 8, bool use_move = false) {
    auto q = std::make_unique<Queue>();
    const auto deadline = Clock::now() + TIMEOUT;
    bool ok = true;

    for (int64_t i = 1; ok && i <= K; ++i) {
        T item = Payload<T>::make(i, n);
        ok = push_retry(*q, item, use_move, deadline);
    }
    for (int64_t i = 1; ok && i <= K; ++i) {
        T out{};
        if (!q->pop(out) || Payload<T>::seq(out) != i) { ok = false; break; }
    }
    T extra{};
    if (ok && q->pop(extra)) ok = false;  // must be empty now

    if (!ok) ++g_failures;
    std::printf("  [%s] single-thread FIFO of %ld  %s\n",
                name, static_cast<long>(K), ok ? "OK" : "FAIL");
}

// MPMC invariant: P producers each push 1..K; C consumers drain until every item is
// consumed. Total count and total sum must match exactly (catches loss + duplication).
template <typename Queue, typename T>
void test_mpmc(const char* name, int producers, int consumers, int64_t K,
               size_t n = 8, bool use_move = false) {
    auto q = std::make_unique<Queue>();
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
                T x{};
                if (q->pop(x)) {
                    local += Payload<T>::seq(x);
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
                T item = Payload<T>::make(i, n);
                if (!push_retry(*q, item, use_move, deadline)) return;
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

// Destroy a queue that still holds items: push K, pop 10, let it go out of scope.
// Passing here only means it returned; `make test-queue-asan` turns a leaked or
// doubly freed node into a failure.
template <typename Queue, typename T>
void test_destroy_nonempty(const char* name, int64_t K) {
    bool ok = true;
    {
        auto q = std::make_unique<Queue>();
        const auto deadline = Clock::now() + TIMEOUT;
        for (int64_t i = 1; ok && i <= K; ++i) {
            T item = Payload<T>::make(i, 4096);
            ok = push_retry(*q, item, false, deadline);
        }
        for (int64_t i = 1; ok && i <= 10; ++i) {
            T out{};
            ok = q->pop(out) && Payload<T>::seq(out) == i;
        }
    }
    if (!ok) ++g_failures;
    std::printf("  [%s] destroy with %ld items left  %s\n",
                name, static_cast<long>(K - 10), ok ? "OK" : "FAIL");
}

// Ring with the default capacity, as a one-parameter template for test_payloads.
template <typename T> using Ring1024 = LockFreeRing<T, 1024>;

// The Part 3 payload matrix for one variant: Bytes<8>, Bytes<4096>, and strings of
// length 8 (SSO, no allocation) and 4096, the strings both copied and moved in.
// fifo_k must stay under 1024 for the ring (no consumer runs during the FIFO push).
template <template <typename> class Q>
void test_payloads(const char* name, int64_t fifo_k) {
    test_fifo<Q<Bytes<8>>, Bytes<8>>      (name, fifo_k);
    test_fifo<Q<Bytes<4096>>, Bytes<4096>>(name, fifo_k);
    test_mpmc<Q<Bytes<8>>, Bytes<8>>      (name, 4, 4, 20'000);
    test_mpmc<Q<Bytes<4096>>, Bytes<4096>>(name, 4, 4, 20'000);
    for (bool mv : {false, true}) {
        for (size_t n : {size_t{8}, size_t{4096}}) {
            test_fifo<Q<std::string>, std::string>(name, fifo_k, n, mv);
            test_mpmc<Q<std::string>, std::string>(name, 4, 4, 20'000, n, mv);
        }
    }
}

int main() {
    std::printf("Single-threaded FIFO:\n");
    test_fifo<MutexQueue<int64_t>, int64_t>      ("MutexQueue      ", 100'000);
    test_fifo<MutexLinkedQueue<int64_t>, int64_t>      ("MutexLinkedQueue", 100'000);
    test_fifo<MutexLinkedQueuePooled<int64_t>, int64_t>("MutexLinkedPooled", 100'000);
    test_fifo<TwoLockQueue<int64_t>, int64_t>          ("TwoLockQueue    ", 100'000);
    test_fifo<TwoLockQueueDeferred<int64_t>, int64_t>  ("TwoLockDeferred ", 100'000);
    test_fifo<MutexQueue<int64_t, ranked_mutex>, int64_t>  ("MutexQueueRanked", 100'000);
    test_fifo<TwoLockQueue<int64_t, ranked_mutex>, int64_t>("TwoLockRanked   ", 100'000);
    test_fifo<TwoLockQueuePooled<int64_t>, int64_t>    ("TwoLockPooled   ", 100'000);
    test_fifo<TwoLockQueueSharded<int64_t>, int64_t>   ("TwoLockSharded  ", 100'000);
    test_fifo<TwoLockQueueLFPoolTagged<int64_t>, int64_t>("TwoLockLFTagged ", 100'000);
    // LockFreeRing is bounded: with no consumer running, K must stay under Capacity (1024)
    // or push() correctly returns false forever and the deadline guard trips.
    test_fifo<LockFreeRing<int64_t>, int64_t>          ("LockFreeRing    ", 1'000);

    std::printf("\nMPMC invariant check:\n");
    test_mpmc<MutexQueue<int64_t>, int64_t>      ("MutexQueue      ", 4, 4, 100'000);
    test_mpmc<MutexQueue<int64_t>, int64_t>      ("MutexQueue      ", 1, 8, 100'000);
    test_mpmc<MutexQueue<int64_t>, int64_t>      ("MutexQueue      ", 8, 1, 100'000);
    test_mpmc<MutexLinkedQueue<int64_t>, int64_t>("MutexLinkedQueue", 4, 4, 100'000);
    test_mpmc<MutexLinkedQueue<int64_t>, int64_t>("MutexLinkedQueue", 1, 8, 100'000);
    test_mpmc<MutexLinkedQueue<int64_t>, int64_t>("MutexLinkedQueue", 8, 1, 100'000);
    test_mpmc<MutexLinkedQueuePooled<int64_t>, int64_t>("MutexLinkedPooled", 4, 4, 100'000);
    test_mpmc<MutexLinkedQueuePooled<int64_t>, int64_t>("MutexLinkedPooled", 1, 8, 100'000);
    test_mpmc<MutexLinkedQueuePooled<int64_t>, int64_t>("MutexLinkedPooled", 8, 1, 100'000);
    test_mpmc<TwoLockQueue<int64_t>, int64_t>    ("TwoLockQueue    ", 4, 4, 100'000);
    test_mpmc<TwoLockQueue<int64_t>, int64_t>    ("TwoLockQueue    ", 1, 8, 100'000);
    test_mpmc<TwoLockQueue<int64_t>, int64_t>    ("TwoLockQueue    ", 8, 1, 100'000);
    test_mpmc<TwoLockQueueDeferred<int64_t>, int64_t>("TwoLockDeferred ", 4, 4, 100'000);
    test_mpmc<TwoLockQueueDeferred<int64_t>, int64_t>("TwoLockDeferred ", 1, 8, 100'000);
    test_mpmc<TwoLockQueueDeferred<int64_t>, int64_t>("TwoLockDeferred ", 8, 1, 100'000);
    // ranked_mutex (checked in this build): the queues must never break their own ranks.
    for (auto [p, c] : {std::pair{4, 4}, std::pair{1, 8}, std::pair{8, 1}}) {
        test_mpmc<MutexQueue<int64_t, ranked_mutex>, int64_t>  ("MutexQueueRanked", p, c, 100'000);
        test_mpmc<TwoLockQueue<int64_t, ranked_mutex>, int64_t>("TwoLockRanked   ", p, c, 100'000);
    }
    test_mpmc<TwoLockQueuePooled<int64_t>, int64_t>("TwoLockPooled   ", 4, 4, 100'000);
    test_mpmc<TwoLockQueuePooled<int64_t>, int64_t>("TwoLockPooled   ", 1, 8, 100'000);
    test_mpmc<TwoLockQueuePooled<int64_t>, int64_t>("TwoLockPooled   ", 8, 1, 100'000);
    test_mpmc<TwoLockQueueSharded<int64_t>, int64_t>("TwoLockSharded  ", 4, 4, 100'000);
    test_mpmc<TwoLockQueueSharded<int64_t>, int64_t>("TwoLockSharded  ", 1, 8, 100'000);
    test_mpmc<TwoLockQueueSharded<int64_t>, int64_t>("TwoLockSharded  ", 8, 1, 100'000);
    test_mpmc<TwoLockQueueLFPoolTagged<int64_t>, int64_t>("TwoLockLFTagged ", 4, 4, 100'000);
    test_mpmc<TwoLockQueueLFPoolTagged<int64_t>, int64_t>("TwoLockLFTagged ", 1, 8, 100'000);
    test_mpmc<TwoLockQueueLFPoolTagged<int64_t>, int64_t>("TwoLockLFTagged ", 8, 1, 100'000);
    test_mpmc<LockFreeRing<int64_t>, int64_t>       ("LockFreeRing    ", 4, 4, 100'000);
    test_mpmc<LockFreeRing<int64_t>, int64_t>       ("LockFreeRing    ", 1, 8, 100'000);
    test_mpmc<LockFreeRing<int64_t>, int64_t>       ("LockFreeRing    ", 8, 1, 100'000);

    std::printf("\nPayload types (array<char,N>, std::string copy/move):\n");
    test_payloads<MutexQueue>      ("MutexQueue      ", 10'000);
    test_payloads<MutexLinkedQueue>("MutexLinkedQueue", 10'000);
    test_payloads<TwoLockQueue>    ("TwoLockQueue    ", 10'000);
    test_payloads<TwoLockQueueDeferred>("TwoLockDeferred ", 10'000);
    test_payloads<Ring1024>        ("LockFreeRing    ", 1'000);

    std::printf("\nDestroy with items still queued (leaks/double frees: run under ASan):\n");
    test_destroy_nonempty<TwoLockQueueDeferred<int64_t>, int64_t>("TwoLockDeferred ", 1'000);
    test_destroy_nonempty<TwoLockQueueDeferred<std::string>, std::string>("TwoLockDeferred ", 1'000);

    std::printf("\n%s (%d failure%s)\n",
                g_failures == 0 ? "ALL PASS" : "FAILURES PRESENT",
                g_failures, g_failures == 1 ? "" : "s");
    return g_failures == 0 ? 0 : 1;
}
