// The pop-side move in every Part 3 variant, out = std::move(node->value), for a
// std::array<char, N> payload. Trivially copyable, so the "move" is an N-byte copy.
#include <array>
#include <cstddef>
#include <utility>

template <std::size_t N> using Bytes = std::array<char, N>;

void move8(Bytes<8>& out, Bytes<8>& in)          { out = std::move(in); }
void move64(Bytes<64>& out, Bytes<64>& in)       { out = std::move(in); }
void move256(Bytes<256>& out, Bytes<256>& in)    { out = std::move(in); }
void move512(Bytes<512>& out, Bytes<512>& in)    { out = std::move(in); }
void move4096(Bytes<4096>& out, Bytes<4096>& in) { out = std::move(in); }
