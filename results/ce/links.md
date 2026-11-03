# Compiler Explorer: std::array<char, N> move (Part 3)

Link: https://godbolt.org/z/Pc6j9bbTq
Compiler: x86-64 gcc 13.4 (`g134`), flags `-std=c++17 -O2 -Wall -Wextra` (no `-march`), AT&T syntax.
Source: `array_move.cpp`; request/response and shortener state saved alongside.

Verification (2026-10-31): the short link's stored state was fetched back
(`/api/shortlinkinfo/Pc6j9bbTq`), recompiled through `/api/compiler/g134/compile`:
same compiler, flags and source; code 0, no stderr; assembly identical to
`array_move.response.json`. A local build with the conda GCC 13.4.0 emits the same
instructions.

## Codegen by N (the pop-side `out = std::move(n->value)`)

| N (bytes) | Instructions | What |
|---|---|---|
| 8 | 3 | one `movq` load + store |
| 64 | 9 | 4 x (`movdqu` load, `movups` store), 16 bytes each |
| 128 | 17 | 8 SSE pairs (local check only, not in the CE source) |
| 256 | 33 | 16 SSE pairs, fully unrolled |
| 512, 1024, 2048, 4096 | 13 | head/tail `movq` + `rep movsq` for the middle |

The switch from unrolled SSE to `rep movsq` happens between 256 and 512 bytes, the same
N at which libstdc++'s deque starts allocating one chunk per element
(`__deque_buf_size`, 512-byte threshold). So `MutexQueue` changes two things at N = 512.

The benchmark binary contains the same inlined `rep movsq` in its producer and consumer
loops for N >= 512 (checked with objdump on `build/bench_queue`), so the listing is the
code being timed, not a stand-in.

## Lining up with measured steps

No measured step lines up with the codegen switch. Between N=256 and N=512, where both
the SSE-to-`rep movsq` switch and the deque one-chunk-per-element rule land, the array
curves keep their slope (e.g. MutexQueue 4x4: 1053 -> 2040 -> 2896 -> 3109 ns at
64/256/512/1024). The large steps in the data sit at N >= 2048 and come from the
allocator (see `../diagnostics-heap-trim.md` and the fan-in perf CSV), not the copy
instruction. The post should show the listing to explain what the copy costs, not to
claim a cliff.
