// two_lock_queue_lf_pool_tagged.hpp -- TwoLockQueueLFPoolTagged: Treiber free-list that
//                                      survives ABA, via a version tag on the head pointer.
//
// TwoLockQueueLFPool is the textbook Treiber stack, and it is wrong: see aba_demo.cpp,
// which reproduces the corruption on demand. The bug is that a compare-exchange on a bare
// pointer cannot tell "the head never moved" from "the head moved away and came back".
//
// The fix is to make the head change value on every modification, so a returning pointer
// no longer compares equal. Rather than a 128-bit pointer+counter pair -- which needs
// cmpxchg16b on x86-64 and LSE CASP on AArch64, i.e. -march flags this lab deliberately
// does not use -- we steal the top 16 bits of the pointer itself:
//
//   63          48 47                                    0
//   +-------------+---------------------------------------+
//   |   version   |            node address               |
//   +-------------+---------------------------------------+
//
// Linux hands out user-space heap addresses below 2^47 on both x86-64 and AArch64 (a
// 48-bit virtual address space, top bit reserved for the kernel), so bits 48-63 of any
// pointer we own are zero and free to borrow. Every push and pop bumps the version, so the
// whole 64-bit word is a plain std::atomic<uint64_t> -- lock-free on both architectures
// with no special build flags.
//
// Honest limitation: the version is 16 bits, so it wraps every 65536 modifications. ABA is
// therefore not eliminated, only made astronomically unlikely -- an interfering thread
// would have to perform an exact multiple of 65536 free-list operations inside another
// thread's compare-exchange window. A full 128-bit tagged pointer or hazard pointers would
// close it properly. This variant exists to get a *correct* lock-free pool onto the
// benchmark, not to be the last word on ABA.

#ifndef SYNC_BENCH_TWO_LOCK_QUEUE_LF_POOL_TAGGED_HPP
#define SYNC_BENCH_TWO_LOCK_QUEUE_LF_POOL_TAGGED_HPP

#include <atomic>
#include <cassert>
#include <cstdint>
#include <mutex>
#include <utility>

#include "nodes.hpp"

namespace sync_bench {

template <typename T>
class TwoLockQueueLFPoolTagged {
    static constexpr int      TAG_SHIFT = 48;
    static constexpr uint64_t PTR_MASK  = (1ULL << TAG_SHIFT) - 1;
    static constexpr uint64_t TAG_MASK  = 0xFFFFULL;

    static uint64_t  pack(Node<T>* p, uint64_t tag) {
        return (reinterpret_cast<uint64_t>(p) & PTR_MASK) | ((tag & TAG_MASK) << TAG_SHIFT);
    }
    static Node<T>*  ptr_of(uint64_t v) { return reinterpret_cast<Node<T>*>(v & PTR_MASK); }
    static uint64_t  tag_of(uint64_t v) { return v >> TAG_SHIFT; }

    // Every node that can reach the free list is born here, so this is the one place the
    // "address fits in 48 bits" assumption needs checking.
    static Node<T>* make_node() {
        Node<T>* n = new Node<T>();
        assert((reinterpret_cast<uint64_t>(n) >> TAG_SHIFT) == 0 &&
               "node address does not fit in 48 bits; tagged pointer packing is invalid");
        return n;
    }

    std::mutex _h;
    std::mutex _t;
    std::atomic<uint64_t> _freeList{0};   // packed (version, Node<T>*); 0 == empty
    Node<T>* head;
    Node<T>* tail;

public:
    TwoLockQueueLFPoolTagged() {
        head = make_node();
        tail = head;
    }

    // Treiber pop, with the version bumped so a recycled node cannot impersonate itself.
    Node<T>* getNode() {
        uint64_t old = _freeList.load(std::memory_order_acquire);
        for (;;) {
            Node<T>* p = ptr_of(old);
            if (p == NULL) return make_node();
            Node<T>* next = p->next.load(std::memory_order_relaxed);
            if (_freeList.compare_exchange_weak(old, pack(next, tag_of(old) + 1),
                                                std::memory_order_acq_rel,
                                                std::memory_order_acquire)) {
                p->next.store(NULL, std::memory_order_relaxed);
                return p;
            }
        }
    }

    // Treiber push. Bumping the version here too means any observer that saw the old head
    // sees a different word, whichever side raced it.
    void freeNode(Node<T>* n) {
        uint64_t old = _freeList.load(std::memory_order_relaxed);
        for (;;) {
            n->next.store(ptr_of(old), std::memory_order_relaxed);
            if (_freeList.compare_exchange_weak(old, pack(n, tag_of(old) + 1),
                                                std::memory_order_acq_rel,
                                                std::memory_order_relaxed))
                return;
        }
    }

    bool push(const T& v) {
        Node<T>* n = getNode();
        n->value = v;
        std::lock_guard l(_t);
        tail->next.store(n, std::memory_order_release);
        tail = n;
        return true;
    }

    bool pop(T& out) {
        Node<T>* old;
        {
            std::lock_guard l(_h);
            auto n = head->next.load(std::memory_order_acquire);
            if (n == NULL) return false;
            out = std::move(n->value);
            old = head;
            head = n;
        }
        freeNode(old);
        return true;
    }

    ~TwoLockQueueLFPoolTagged() {
        {
            std::lock_guard l1(_h);
            std::lock_guard l2(_t);
            while (head) {
                auto old = head;
                head = head->next.load(std::memory_order_acquire);
                delete old;
            }
        }
        Node<T>* f = ptr_of(_freeList.load(std::memory_order_acquire));
        while (f) {
            auto old = f;
            f = f->next.load(std::memory_order_relaxed);
            delete old;
        }
    }
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_TWO_LOCK_QUEUE_LF_POOL_TAGGED_HPP