// test_ranked_mutex_release.cpp -- ranked_mutex with NDEBUG: the checks and the rank/name
// storage must compile out, leaving a plain std::mutex. Build: make test-locking

#include "../ranked_mutex.hpp"
#include "../ranked_condition_variable.hpp"

#include <chrono>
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
    ranked_condition_variable cv;
    std::unique_lock outer(a);
    std::lock_guard inner(b);
    if (cv.wait_for(outer, std::chrono::milliseconds(1), [] { return false; }) || !outer.owns_lock())
        return 1;
    std::printf("ranked_mutex (release build):\n  [inverted_order_unchecked  ] OK\n"
                "  [outer_wait_unchecked      ] OK\n\nALL PASS (0 failures)\n");
    return 0;
}
