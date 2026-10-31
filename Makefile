CXX      ?= g++
CXXFLAGS  = -std=c++17 -O2 -Wall -Wextra -pthread

.PHONY: all test test-modern bench bench-modern test-queue test-queue-tsan test-queue-asan bench-queue aba-demo clean

# All queue variant headers -- listed as prerequisites so editing any one triggers a rebuild.
QUEUE_HDRS = $(wildcard queue/examples/*.hpp)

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
build/bench_queue: queue/benchmarks/bench_queue.cpp $(QUEUE_HDRS) | build
	$(CXX) $(CXXFLAGS) queue/benchmarks/bench_queue.cpp -o $@

bench-queue: build/bench_queue
	./build/bench_queue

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
