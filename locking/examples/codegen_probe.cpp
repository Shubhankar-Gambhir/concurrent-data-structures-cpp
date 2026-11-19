// codegen_probe.cpp -- the two functions the locking post compares in assembly (and on
// Compiler Explorer, results/locking/ce/). check_codegen.sh compiles this file.
#include "../ranked_mutex.hpp"

void with_std(std::mutex& m, int& x) {
    std::lock_guard l(m);
    ++x;
}

void with_ranked(sync_bench::ranked_mutex& m, int& x) {
    std::lock_guard l(m);
    ++x;
}
