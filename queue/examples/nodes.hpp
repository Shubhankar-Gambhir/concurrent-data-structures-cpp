// nodes.hpp -- linked-list node types shared by the linked queue variants.

#ifndef SYNC_BENCH_QUEUE_NODES_HPP
#define SYNC_BENCH_QUEUE_NODES_HPP

#include <atomic>
#include <cstddef>
#include <utility>

namespace sync_bench {

// Atomic `next` -- for the two-lock queues, where a producer and a consumer touch the
// same link at the empty boundary (release on publish in push, acquire on read in pop).
template <typename T>
struct Node {
    T value{};
    std::atomic<Node*> next{NULL};
    Node() = default;
    explicit Node(const T& v) : value(v) {}
    explicit Node(T&& v) : value(std::move(v)) {}
};

// Plain `next` -- for the single-mutex linked queues, where one lock orders everything,
// so no atomic ordering is needed on the link.
template <typename T>
struct NodeNA {
    T value{};
    NodeNA* next = NULL;
    NodeNA() = default;
    explicit NodeNA(const T& v) : value(v) {}
    explicit NodeNA(T&& v) : value(std::move(v)) {}
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_QUEUE_NODES_HPP
