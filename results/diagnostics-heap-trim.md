# Diagnostic: glibc heap trimming vs copy location (Xeon, 2026-11-03)

Trigger: at 4x4 / N=4096 the sweep shows TwoLockQueue ~4-5x slower than
TwoLockQueueDeferred for std::string too, where the in-lock work is a 32-byte pointer
swap, not a 4 KB copy. A solo run of TwoLockQueueDeferred (array, 4096, 4x4, 200k items)
came out at 6874 ns against the sweep's 1273.

Method: each variant in its own process (`--variant`), 4x4, 1M items/producer, warmup +
3 runs; `perf stat -e page-faults`. "notrim" =
`GLIBC_TUNABLES=glibc.malloc.trim_threshold=17179869184:glibc.malloc.top_pad=1073741824`
(glibc 2.28): the heap is never returned to the kernel, so freed pages are reused instead
of being faulted back in.

| payload | N | variant | default ns (med,min,max) | page faults | notrim ns (med,min,max) | page faults |
|---|---:|---|---|---:|---|---:|
| array | 2048 | TwoLockQueue | 3764, 3484, 3861 | 8.6M | 1532, 1506, 1788 | 3.1M |
| array | 2048 | TwoLockQueueDeferred | 2838, 2220, 2945 | 6.8M | 1229, 1220, 1346 | 1.4M |
| array | 4096 | TwoLockQueue | 6906, 6502, 7231 | 17.8M | 1943, 1771, 1989 | 5.8M |
| array | 4096 | TwoLockQueueDeferred | 1212, 1209, 5973 | 8.8M | 1301, 1272, 1320 | 2.4M |
| string | 4096 | TwoLockQueue | 5855, 5715, 6354 | 16.4M | 1318, 1299, 1406 | 3.4M |
| string | 4096 | TwoLockQueueDeferred | 1264, 1259, 5860 | 8.9M | 1284, 1260, 1633 | 2.9M |
| string-move | 4096 | TwoLockQueue | 6119, 5388, 6166 | 15.7M | 1448, 1344, 1939 | 5.1M |
| string-move | 4096 | TwoLockQueueDeferred | 1205, 1196, 6106 | 9.2M | 1370, 1274, 1523 | 2.9M |

(16M items are pushed per process: warmup + 3 runs x 4 producers x 1M.)

Findings:
- Default glibc is bimodal at large N: a fast mode (~1.2-1.3 us) and a slow mode
  (~5-7 us, ~1 page fault per item, millions of context switches). Which mode a run
  lands in depends on process history: the sweep ran all five variants in one process,
  and TwoLockQueueDeferred came out fast there but slow when run alone at N=2048.
- With trimming off, the copy-location effect is 1.25x at 2 KB and 1.5x at 4 KB
  (array), and zero for std::string (in-lock work is a pointer swap). This is thesis B's
  real size.
- The 4-5x gaps in the sweep at N >= 2048 are mostly the allocator trimming and
  re-faulting the heap, amplified by whichever variant holds its lock longer.
