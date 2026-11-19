// test_ranked_mutex_release.cpp -- ranked_mutex with NDEBUG: the checks and the rank/name
// storage must compile out, leaving a plain std::mutex. Build: make test-locking

#include "../ranked_mutex.hpp"

#include <cstdio>
#include <mutex>

#ifndef NDEBUG
#error "build this test with -DNDEBUG"
#endif

using namespace sync_bench;

static_assert(sizeof(ranked_mutex) == sizeof(std::mutex),
              "with NDEBUG, ranked_mutex must be exactly a std::mutex");

int main() {
    ranked_mutex a{20, "A"}, b{10, "B"};
    b.lock();
    a.lock();          // the wrong order: checked builds abort here, release builds don't
    a.unlock();
    b.unlock();
    std::printf("ranked_mutex (release build):\n  [inverted_order_unchecked  ] OK\n\nALL PASS (0 failures)\n");
    return 0;
}
