# Re-run summary (Xeon, 2026-11-03..04): one process per variant, N >= 1024

Files: `xeongoldgc01-7ce2f5b-<payload>-n<N>-solo.csv` (default glibc 2.28) and
`...-solo-notrim.csv` (`GLIBC_TUNABLES=glibc.malloc.trim_threshold=17179869184:glibc.malloc.top_pad=1073741824`).
Default 42507 s, notrim 26432 s, -O3 check 5812 s; 0 FAIL rows.

## Copy location, isolated (trimming off): TwoLockQueue / TwoLockQueueDeferred

| payload | mix | 1024 | 2048 | 4096 |
|---|---|---:|---:|---:|
| array | 4x4 | 1.12x | 1.28x | 1.54x |
| array | 16x16 | 1.06x | 1.15x | 1.41x |
| array | 2x2, 8x8 at 4096 | | | 1.49x, 1.37x |
| string | 4x4 | 1.03x | 1.00x | 1.11x |
| string | 16x16 | 1.00x | 0.96x | 1.10x |
| string-move | 4x4 | 1.07x | 1.04x | 1.04x |
| array | 15x1 (one consumer) | 1.04x | 0.97x | 0.70x |

Thesis B at its honest size: grows with N for array payloads with several consumers (to
~1.4-1.5x at 4 KB); ~1.0 for strings, whose in-lock work is a pointer swap (control).
With one consumer the deferred variant is slower at large N (0.70x at 15x1/4096,
0.75-0.81x for strings); mechanism not yet established (not measured).

## Default glibc is mode-switching, not variant-specific

Running each variant in its own process removed the order dependence but not the
bimodality: at N >= 2048 a cell lands in a fast (~1-2 us) or slow (~5-10 us) mode per
process. Examples at 4096: TwoLockQueue 15x1 1447 (solo) vs 10260 (sweep);
TwoLockQueueDeferred 16x16 6893 (solo) vs 1357 (sweep). 42 of 425 solo-default cells
have max/min > 1.5 across their 5 runs (27 of 405 with trimming off, mostly ring and
1x1/fan-out cells).

## Fan-in at 4 KB is the same trimming effect (corrects the checkpoint note)

| 4096 array, ns/item | sweep | solo default | solo notrim |
|---|---:|---:|---:|
| MutexLinkedQueue 15x1 | 10181 | 10480 | 1930 |
| TwoLockQueue 15x1 | 10260 | 1447 | 1015 |
| TwoLockQueueDeferred 15x1 | 10257 | 9950 | 1449 |
| MutexQueue 15x1 | 13795 | 13907 | 6480 |

The ~1 page fault per item in `perf-fanin.csv` (default glibc) is the slow mode, not an
unavoidable backlog cost: with trimming off the linked variants drop 5-10x.
MutexQueue stays slow (both copies plus, for N >= 512, a deque chunk allocation, all
inside its one lock).

## Ring

LockFreeRing1024 is fastest in every mix at 4 KB in all three runs (488-1437 ns) and is
unaffected by the trimming switch: it never allocates.

## -O3 spot check (4x4, 15x1 at N = 8, 512, 4096; one process per variant)

-O3 and -O2 agree within run-to-run spread (mostly within +/-10%) everywhere except
cells that flipped glibc mode between the two processes (TwoLockQueueDeferred 4096:
4x4 4286 vs 1150, 15x1 1294 vs 9950) and the noisy ring 15x1 at N=8 (443 vs 780; its
-O2 runs span 464-841). The payload copy codegen is identical at both levels
(`ce/links.md`). Conclusion for the post: -O3 does not change the results.
