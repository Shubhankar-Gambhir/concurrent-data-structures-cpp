# Concurrent Data Structures and Algorithms in C++

Measure the real cost of concurrency primitives. Each data structure lives in its
own directory with correctness tests, a multi-threaded benchmark harness, and
C++17 baseline + C++20 modern variants.

Portable: Linux (with core pinning) and macOS (Apple Silicon / x86).

## Data structures

### [`counter/`](counter/) -- Concurrent counter (current)

Four C++17 counter implementations (mutex, atomic-relaxed, atomic-seq_cst,
LongAdder-style striped), plus three C++20 variants (`std::atomic_ref`,
`atomic::wait/notify`). Benchmarked across thread counts with cache-line
padding as a controlled variable.

### [`queue/`](queue/) -- Concurrent MPMC queue (in progress)

Multi-producer / multi-consumer queue variants (mutex baseline, two-lock
Michael-Scott, lock-free ring). Run the correctness suite with `make test-queue`
(`make test-queue-tsan` / `make test-queue-asan` for the sanitizer builds).

Payload-size experiment (blog Part 3): `queue/examples/payload.hpp` holds the
payload types (`std::array<char, N>`, `std::string`), and
`queue/examples/two_lock_queue_deferred.hpp` is the two-lock queue that moves the
popped value out after releasing the head lock. `build/bench_queue --payload
{int64|array|string|string-move} --n N` runs one configuration and prints CSV;
`scripts/run_part3.sh` drives the resumable sweeps (see its header for `SOLO`,
`SIZES`, `SKIP`, `CELL_TIMEOUT` and the glibc-tunables runs), and
`scripts/tables.py` turns the CSVs into markdown tables. Raw results, the
heap-trim diagnostic and the Compiler Explorer listings are under `results/`.

### [`locking/`](locking/) -- Lock-rank checking

[`ranked_mutex`](locking/ranked_mutex.hpp) checks each blocking acquisition
against the lowest rank the thread holds. A violation aborts with both lock
names. `try_lock()` skips the check but records successful acquisitions.
Define `NDEBUG` consistently across translation units to compile out the checks.

[`ranked_condition_variable`](locking/ranked_condition_variable.hpp) accepts a
`std::unique_lock<sync_bench::ranked_mutex>` for `wait`, `wait_for` and `wait_until`.
It checks the order **before releasing the mutex**, not just on reacquisition.
An already-true predicate skips the check because no lock is released.

```cpp
#include "locking/ranked_condition_variable.hpp"

sync_bench::ranked_mutex a{20, "A"}, b{10, "B"};
sync_bench::ranked_condition_variable cv;
bool ready = false;  // protected by b

void wait_for_ready() {
    std::unique_lock outer(a);
    std::unique_lock inner(b);
    cv.wait(inner, [] { return ready; });
}

void signal_ready() {
    std::lock_guard guard(b);
    ready = true;
    cv.notify_all();
}
```

Waiting on `outer` while holding `inner` would require reacquiring rank 20
while holding rank 10, so a checked build aborts before sleeping. Waiting on
`inner` preserves rank order but can still hang if the notifier needs `a`.

The wrapper waits on a native `std::condition_variable`, so concurrent waiters must all use
the same mutex. With `NDEBUG` a wait makes the same calls as the native one.
`ranked_mutex` also works with `std::condition_variable_any`, but that checks the order only
on reacquisition, and it locks an internal mutex on every wait and notify, in release builds
too. [`bench_wait`](locking/benchmarks/bench_wait.cpp) measures both.

```bash
make test-locking test-locking-tsan demo-locking codegen-locking
make bench-lock-smoke bench-uncontended-smoke bench-wait-smoke
scripts/run_locking.sh
scripts/run_wait.sh          # about 11 minutes on the Xeon; needs CPUs 0 and 2 idle
for mode in release checked debug; do
    ./build/bench_uncontended_$mode
done
```

The smoke tests build all nine benchmark binaries. The queue sweep runs one
process per configuration and writes CSVs under `results/locking/`. The
uncontended binaries print nanoseconds per lock/unlock pair to stdout.

[Recorded results](results/locking/): the Xeon Gold 6130 runs used GCC 13.4.0.
The [ARM files](results/locking/arm/) are two independent sweeps on 16-core
Neoverse-N1 instances with glibc 2.39 and GCC 13.3.0. Instance 1 used Ubuntu's
`13.3.0-6ubuntu2~24.04.1` package and instance 2 used `13.3.0-6ubuntu2~24.04.2`.
Both ran revision `55c44f1`. Compare `*Ranked` rows in the checked and release
CSVs to see the effect of enabling rank checks at `-O3`.

The condition-variable sweep is
[`xeongoldgc01-055b5d5-wait.csv`](results/locking/xeongoldgc01-055b5d5-wait.csv): Xeon Gold
6130, GCC 13.4.0, glibc 2.28, revision `055b5d5`, one row per process and seven processes
per configuration. Compare medians across the seven. In release builds `any` and
`any_ranked` run the same instructions, so the gap between them is the noise floor.

## Key findings (Intel Xeon Gold 6130, GCC 11, -O2)

| Variant (32 threads) | ops/sec | vs AtomicCounter |
|-----------------------|---------|-------------------|
| Striped\<Atomic, aligned\> | 2,459M | 85x faster |
| Striped\<Atomic, **unaligned**\> | 79M | 2.7x faster |
| AtomicCounter (relaxed) | 29M | baseline |
| AtomicSeqCstCounter | 29M | identical on x86 |
| MutexCounter | 6.9M | 4.2x slower |

- **False sharing penalty: 31x** (aligned vs unaligned striped counter)
- **relaxed vs seq_cst: identical on x86** (both compile to `lock xadd`)
- **`std::atomic_ref` (C++20): zero overhead** vs `std::atomic`
- **`notify_one`: 48% overhead** when called unconditionally in a hot loop

## Build and run

```bash
# C++17 baseline
make test          # correctness smoke test (single + multi-threaded)
make bench         # benchmark all variants

# C++20 (atomic_ref, wait/notify -- needs GCC 11+ or Clang 14+)
make test-modern   # correctness smoke test for C++20 variants
make bench-modern  # benchmark all variants including C++20
```

## Counter variants

### C++17 baseline (`counter/examples/counter.hpp`)

| Type | Implementation |
|------|---------------|
| `MutexCounter` | `std::mutex` + `lock_guard`, RAII |
| `AtomicCounter` | `std::atomic<int64_t>`, relaxed `fetch_add` |
| `AtomicSeqCstCounter` | same, seq_cst -- measures memory-order delta |
| `StripedCounter<T, N, Align>` | N padded cells, one per thread (LongAdder pattern) |

### C++20 variants (`counter/examples/counter_modern.hpp`)

| Type | C++20 feature |
|------|--------------|
| `AtomicRefCounter` | `std::atomic_ref` over a plain `int64_t` |
| `WaitNotifyCounter` | `atomic::wait` / `notify_one` |
| `ModernStripedCounter<N, Align>` | `atomic_ref` cells instead of `std::atomic` wrapper |

## Benchmark methodology

- Synchronized start (atomic go-flag; all threads begin together)
- Core pinning on Linux (`pthread_setaffinity_np`; no-op on macOS)
- Post-run invariant check (`get() == threads * iterations`)
- Warmup run before measured runs
- Median of 5 runs with min/max spread reported
- `volatile` sink to defeat dead-code elision

## Hardware tested

- Intel Xeon Gold 6130 @ 2.10 GHz (2x16 cores, 64 logical CPUs, Skylake)

## License

MIT
