// codegen_probe_wait.cpp -- the same wait through std::condition_variable and through
// ranked_condition_variable. check_codegen.sh compares them in a release build.
#include "../ranked_condition_variable.hpp"

void wait_native(std::condition_variable& cv, std::unique_lock<std::mutex>& l, bool& ready) {
    cv.wait(l, [&] { return ready; });
}

void wait_ranked(sync_bench::ranked_condition_variable& cv,
                 std::unique_lock<sync_bench::ranked_mutex>& l, bool& ready) {
    cv.wait(l, [&] { return ready; });
}

static_assert(sizeof(sync_bench::ranked_condition_variable) == sizeof(std::condition_variable),
              "the wrapper adds no state, checked or not");
