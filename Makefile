CXX      ?= g++
CXXFLAGS  = -std=c++17 -O2 -Wall -Wextra -pthread

.PHONY: all test test-modern bench bench-modern test-queue test-queue-tsan test-queue-asan bench-queue bench-queue-smoke bench-queue-elision test-locking test-locking-tsan demo-locking codegen-locking bench-lock-smoke bench-uncontended-smoke bench-wait-smoke aba-demo clean

# All queue variant headers -- listed as prerequisites so editing any one triggers a rebuild.
QUEUE_HDRS = $(wildcard queue/examples/*.hpp) $(wildcard locking/*.hpp)

all: build/test_counter build/bench_counter

# --- Counter: correctness tests ---

build/test_counter: counter/examples/test_counter.cpp counter/examples/counter.hpp | build
	$(CXX) $(CXXFLAGS) $< -o $@

test: build/test_counter
	./build/test_counter

build/test_counter_modern: counter/examples/test_counter_modern.cpp counter/examples/counter_modern.hpp | build
	$(CXX) -std=c++20 -O2 -Wall -Wextra -pthread $< -o $@

test-modern: build/test_counter_modern
	./build/test_counter_modern

# Queue: correctness test
build/test_queue: queue/examples/test_queue.cpp $(QUEUE_HDRS) | build
	$(CXX) $(CXXFLAGS) queue/examples/test_queue.cpp -o $@

test-queue: build/test_queue
	./build/test_queue

# Queue: the same test under ThreadSanitizer and AddressSanitizer (+UBSan, LeakSanitizer)
build/test_queue_tsan: queue/examples/test_queue.cpp $(QUEUE_HDRS) | build
	$(CXX) -std=c++17 -O1 -g -Wall -Wextra -pthread -fsanitize=thread queue/examples/test_queue.cpp -o $@

test-queue-tsan: build/test_queue_tsan
	./build/test_queue_tsan

build/test_queue_asan: queue/examples/test_queue.cpp $(QUEUE_HDRS) | build
	$(CXX) -std=c++17 -O1 -g -Wall -Wextra -pthread -fsanitize=address,undefined queue/examples/test_queue.cpp -o $@

test-queue-asan: build/test_queue_asan
	./build/test_queue_asan

# Queue: standalone ABA reproducer for the naive Treiber free-list (expected to fail)
build/aba_demo: queue/examples/aba_demo.cpp $(QUEUE_HDRS) | build
	$(CXX) $(CXXFLAGS) queue/examples/aba_demo.cpp -o $@

aba-demo: build/aba_demo
	./build/aba_demo

# Queue: throughput benchmark
# -static-libstdc++ pins the compiler's own runtime: std::string's out-of-line code
# lives in libstdc++.so, and the conda envs all rpath to the newest (15.2) one.
build/bench_queue: queue/benchmarks/bench_queue.cpp $(QUEUE_HDRS) | build
	$(CXX) $(CXXFLAGS) queue/benchmarks/bench_queue.cpp -static-libstdc++ -o $@

bench-queue: build/bench_queue
	./build/bench_queue --payload int64

# Same benchmark at -O3, for the "why not -O3?" spot check (Part 3 methodology).
build/bench_queue_O3: queue/benchmarks/bench_queue.cpp $(QUEUE_HDRS) | build
	$(CXX) $(CXXFLAGS:-O2=-O3) queue/benchmarks/bench_queue.cpp -static-libstdc++ -o $@

# Lock-rank benchmark builds (locking post): release = -O3 -DNDEBUG, checked = -O3 with
# ranked_mutex checks on, debug = -Og with checks on.
build/bench_lock_release: queue/benchmarks/bench_queue.cpp $(QUEUE_HDRS) | build
	$(CXX) $(LOCK_FLAGS) -O3 -DNDEBUG $< -o $@

build/bench_lock_checked: queue/benchmarks/bench_queue.cpp $(QUEUE_HDRS) | build
	$(CXX) $(LOCK_FLAGS) -O3 $< -o $@

build/bench_lock_debug: queue/benchmarks/bench_queue.cpp $(QUEUE_HDRS) | build
	$(CXX) $(LOCK_FLAGS) -Og $< -o $@

LOCK_BENCHES = build/bench_lock_release build/bench_lock_checked build/bench_lock_debug

# Uncontended lock/unlock microbenchmark: the rank check's own cost, which the queue harness
# cannot resolve (code-placement effects there exceed it). Same three builds.
build/bench_uncontended_release: locking/benchmarks/bench_uncontended.cpp $(LOCK_HDRS) | build
	$(CXX) $(LOCK_FLAGS) -O3 -DNDEBUG $< -o $@

build/bench_uncontended_checked: locking/benchmarks/bench_uncontended.cpp $(LOCK_HDRS) | build
	$(CXX) $(LOCK_FLAGS) -O3 $< -o $@

build/bench_uncontended_debug: locking/benchmarks/bench_uncontended.cpp $(LOCK_HDRS) | build
	$(CXX) $(LOCK_FLAGS) -Og $< -o $@

UNCONTENDED = build/bench_uncontended_release build/bench_uncontended_checked build/bench_uncontended_debug

bench-uncontended-smoke: $(UNCONTENDED)
	bash locking/examples/check_bench_uncontended.sh $(UNCONTENDED)

# Condition-variable waits: native, condition_variable_any and the rank-checked wrapper.
build/bench_wait_release: locking/benchmarks/bench_wait.cpp $(LOCK_HDRS) | build
	$(CXX) $(LOCK_FLAGS) -O3 -DNDEBUG $< -o $@

build/bench_wait_checked: locking/benchmarks/bench_wait.cpp $(LOCK_HDRS) | build
	$(CXX) $(LOCK_FLAGS) -O3 $< -o $@

build/bench_wait_debug: locking/benchmarks/bench_wait.cpp $(LOCK_HDRS) | build
	$(CXX) $(LOCK_FLAGS) -Og $< -o $@

WAIT_BENCHES = build/bench_wait_release build/bench_wait_checked build/bench_wait_debug

bench-wait-smoke: $(WAIT_BENCHES)
	bash locking/examples/check_bench_wait.sh $(WAIT_BENCHES)

bench-lock-smoke: $(LOCK_BENCHES)
	bash locking/examples/check_bench_lock.sh $(LOCK_BENCHES)

# Smoke: every payload configuration, variant and mix with tiny counts; all 315 rows OK.
SMOKE = --iters 2000 --runs 1
bench-queue-smoke: build/bench_queue
	./build/bench_queue --payload int64 $(SMOKE) > build/smoke.csv
	for p in array string string-move; do for n in 8 4096; do \
	    ./build/bench_queue --payload $$p --n $$n $(SMOKE) | tail -n +2 >> build/smoke.csv || exit 1; \
	done; done
	@awk -F, 'NR > 1 { rows++; if ($$NF != "OK") bad++ } \
	    END { printf "smoke: %d rows, %d not OK\n", rows, bad; exit (rows != 315 || bad > 0) }' build/smoke.csv

# Elision guard: at 1x1 a 4 KB payload must cost > 2x an 8-byte one for every variant,
# or the compiler has dropped part of the copy.
ELISION = --payload array --mix 1x1 --iters 200000 --runs 3
bench-queue-elision: build/bench_queue
	./build/bench_queue $(ELISION) --n 8 > build/elision8.csv
	./build/bench_queue $(ELISION) --n 4096 > build/elision4096.csv
	@awk -F, 'FNR == 1 { next } NR == FNR { a[$$1] = $$7; next } \
	    { r = (a[$$1] > 0) ? $$7 / a[$$1] : 0; rows++; \
	      printf "%-22s n=8 %8.1f ns  n=4096 %8.1f ns  x%.1f\n", $$1, a[$$1], $$7, r; \
	      if (!(r > 2)) bad++ } \
	    END { exit (rows != 5 || bad > 0) }' build/elision8.csv build/elision4096.csv

# --- Locking: ranked_mutex ---
# Same flags as the locking benchmark builds (see the locking post's methodology).
LOCK_FLAGS = -std=c++17 -Wall -Wextra -pthread -static-libstdc++ -falign-functions=64 -falign-loops=64
LOCK_HDRS  = $(wildcard locking/*.hpp)

build/test_ranked_mutex: locking/examples/test_ranked_mutex.cpp $(LOCK_HDRS) | build
	$(CXX) $(LOCK_FLAGS) -O2 $< -o $@

build/test_ranked_mutex_release: locking/examples/test_ranked_mutex_release.cpp $(LOCK_HDRS) | build
	$(CXX) $(LOCK_FLAGS) -O2 -DNDEBUG $< -o $@

test-locking: build/test_ranked_mutex build/test_ranked_mutex_release
	./build/test_ranked_mutex
	./build/test_ranked_mutex_release

# Threaded cases only: fork-based death tests are not supported under ThreadSanitizer.
build/test_ranked_mutex_tsan: locking/examples/test_ranked_mutex.cpp $(LOCK_HDRS) | build
	$(CXX) -std=c++17 -Wall -Wextra -pthread -O1 -g -fsanitize=thread $< -o $@

test-locking-tsan: build/test_ranked_mutex_tsan
	./build/test_ranked_mutex_tsan --tsan-subset

# ABBA demo: the same two-mutex program under ThreadSanitizer (std::mutex) and with
# ranked_mutex checks on; check_abba_demo.sh asserts what each one reports.
build/abba_tsan: locking/examples/abba_demo.cpp | build
	$(CXX) -std=c++17 -Wall -Wextra -pthread -O1 -g -fsanitize=thread $< -o $@

build/abba_ranked: locking/examples/abba_demo.cpp $(LOCK_HDRS) | build
	$(CXX) $(LOCK_FLAGS) -O2 -DUSE_RANKED $< -o $@

demo-locking: build/abba_tsan build/abba_ranked
	bash locking/examples/check_abba_demo.sh

# Codegen claims: release ranked_mutex == std::mutex at -O2/-O3; no TLS guard when checked.
codegen-locking: | build
	CXX="$(CXX)" bash locking/examples/check_codegen.sh

# --- Counter: benchmarks ---

build/bench_counter: counter/benchmarks/bench_counter.cpp counter/examples/counter.hpp | build
	$(CXX) $(CXXFLAGS) $< -o $@

bench: build/bench_counter
	./build/bench_counter

build/bench_counter_modern: counter/benchmarks/bench_counter.cpp counter/examples/counter.hpp counter/examples/counter_modern.hpp | build
	$(CXX) -std=c++20 -O2 -Wall -Wextra -pthread $< -o $@

bench-modern: build/bench_counter_modern
	./build/bench_counter_modern

build:
	mkdir -p build

clean:
	rm -rf build
