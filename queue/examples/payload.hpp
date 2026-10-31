// payload.hpp -- payload types for the queue tests and benchmark.
//
// Every payload carries an int64_t sequence number so the MPMC count/checksum
// invariant works the same for any type:
//   int64_t            -- the value is the sequence number (Parts 1 and 2)
//   Bytes<N>           -- std::array<char, N>; sequence in the first 8 bytes. Trivially
//                         copyable, so a move costs the same N bytes as a copy.
//   std::string        -- length n, sequence in the first 8 chars. Copy allocates and
//                         copies n bytes (for n > 15; n <= 15 fits the SSO buffer);
//                         move transfers the pointer.

#ifndef SYNC_BENCH_QUEUE_PAYLOAD_HPP
#define SYNC_BENCH_QUEUE_PAYLOAD_HPP

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace sync_bench {

template <size_t N>
using Bytes = std::array<char, N>;

template <typename T>
struct Payload;

template <>
struct Payload<int64_t> {
    static int64_t make(int64_t seq, size_t) { return seq; }
    static void stamp(int64_t& p, int64_t seq) { p = seq; }
    static int64_t seq(const int64_t& p) { return p; }
};

template <size_t N>
struct Payload<Bytes<N>> {
    static_assert(N >= sizeof(int64_t), "payload must hold the 8-byte sequence number");
    static Bytes<N> make(int64_t s, size_t) {
        Bytes<N> p;
        p.fill('x');
        stamp(p, s);
        return p;
    }
    static void stamp(Bytes<N>& p, int64_t s) { std::memcpy(p.data(), &s, sizeof s); }
    static int64_t seq(const Bytes<N>& p) {
        int64_t s;
        std::memcpy(&s, p.data(), sizeof s);
        return s;
    }
};

template <>
struct Payload<std::string> {
    static std::string make(int64_t s, size_t n) {
        assert(n >= sizeof(int64_t));
        std::string p(n, 'x');
        stamp(p, s);
        return p;
    }
    static void stamp(std::string& p, int64_t s) { std::memcpy(p.data(), &s, sizeof s); }
    static int64_t seq(const std::string& p) {
        int64_t s;
        std::memcpy(&s, p.data(), sizeof s);
        return s;
    }
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_QUEUE_PAYLOAD_HPP
