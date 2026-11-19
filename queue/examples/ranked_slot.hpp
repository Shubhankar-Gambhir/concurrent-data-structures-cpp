// ranked_slot.hpp -- lets a queue name and rank its mutexes without caring which mutex
// type it was given.
//
// RankedSlot<M>(rank, name) is an M. If M can be constructed from (int, const char*),
// as ranked_mutex can, it is built from them; otherwise (std::mutex) the arguments are
// ignored and M is default-constructed, exactly as before the queues took a Mutex
// parameter. Deliberately does not include ranked_mutex.hpp.

#ifndef SYNC_BENCH_RANKED_SLOT_HPP
#define SYNC_BENCH_RANKED_SLOT_HPP

#include <type_traits>

namespace sync_bench {

template <typename M, bool = std::is_constructible_v<M, int, const char*>>
struct RankedSlot : M {
    RankedSlot(int rank, const char* name) : M(rank, name) {}
};

template <typename M>
struct RankedSlot<M, false> : M {
    RankedSlot(int /*rank*/, const char* /*name*/) {}
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_RANKED_SLOT_HPP
