// abba_demo.cpp -- two code paths over two mutexes, A and B:
//   good: lock A, then B        bad: lock B, then A
// Each path runs in its own thread; `both` runs good, joins it, then runs bad, so the
// two orders never overlap and the program never actually deadlocks.
//
// Built two ways (make demo-locking):
//   abba_tsan    std::mutex under -fsanitize=thread: reports a lock-order inversion
//                only for `both`, when it has seen both orders in one process
//   abba_ranked  ranked_mutex, A = rank 20, B = rank 10, checks on: aborts in `bad`
//                the first time it runs, with or without `good` before it
//
// Usage: abba_<build> good|bad|both

#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>

#ifdef USE_RANKED
#include "../ranked_mutex.hpp"
static sync_bench::ranked_mutex a{20, "A"}, b{10, "B"};
#else
static std::mutex a, b;
#endif

static void good() {
    std::lock_guard la(a);
    std::lock_guard lb(b);
}

static void bad() {
    std::lock_guard lb(b);
    std::lock_guard la(a);
}

int main(int argc, char** argv) {
    const char* mode = argc > 1 ? argv[1] : "";
    bool run_good = !std::strcmp(mode, "good") || !std::strcmp(mode, "both");
    bool run_bad  = !std::strcmp(mode, "bad")  || !std::strcmp(mode, "both");
    if (!run_good && !run_bad) {
        std::fprintf(stderr, "usage: %s good|bad|both\n", argv[0]);
        return 2;
    }
    if (run_good) std::thread(good).join();
    if (run_bad)  std::thread(bad).join();
    std::printf("%s: finished\n", mode);
    return 0;
}
