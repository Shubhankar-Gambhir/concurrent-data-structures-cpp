# int64 baseline: Part 3 harness vs Part 2 published (Xeon)

New harness = heap-built queue, asm escape on each pop, -static-libstdc++; 1M items/producer, 5 runs, median. Ratio = new / Part 2.

| Mix | Variant | Part 2 ns | New ns | Ratio | New min-max |
|---|---|---:|---:|---:|---|
| 1P x 1C | MutexQueue | 379 | 220.7 | 0.58 | 218-224 |
| 1P x 1C | TwoLockQueue | 993 | 619.4 | 0.62 | 581-648 |
| 1P x 1C | LockFreeRing1024 | 90 | 118.9 | 1.32 | 60-127 |
| 2P x 2C | MutexQueue | 611 | 533.7 | 0.87 | 528-542 |
| 2P x 2C | TwoLockQueue | 743 | 659.2 | 0.89 | 653-665 |
| 2P x 2C | LockFreeRing1024 | 424 | 312.0 | 0.74 | 311-331 |
| 4P x 4C | MutexQueue | 596 | 558.8 | 0.94 | 552-564 |
| 4P x 4C | TwoLockQueue | 1104 | 1267.1 | 1.15 | 1214-1302 |
| 4P x 4C | LockFreeRing1024 | 472 | 346.9 | 0.74 | 345-356 |
| 8P x 8C | MutexQueue | 593 | 552.3 | 0.93 | 544-661 |
| 8P x 8C | TwoLockQueue | 1227 | 1195.6 | 0.97 | 1188-1207 |
| 8P x 8C | LockFreeRing1024 | 505 | 496.3 | 0.98 | 494-499 |
| 16P x 16C | MutexQueue | 576 | 562.0 | 0.98 | 560-566 |
| 16P x 16C | TwoLockQueue | 1203 | 1252.9 | 1.04 | 1196-1291 |
| 16P x 16C | LockFreeRing1024 | 598 | 476.8 | 0.80 | 466-487 |
| 1P x 8C | MutexQueue | 2141 | 2052.3 | 0.96 | 1892-2207 |
| 1P x 8C | TwoLockQueue | 886 | 679.9 | 0.77 | 678-684 |
| 1P x 8C | LockFreeRing1024 | 433 | 412.0 | 0.95 | 405-428 |
| 1P x 15C | MutexQueue | 3762 | 3702.3 | 0.98 | 3504-3719 |
| 1P x 15C | TwoLockQueue | 810 | 744.3 | 0.92 | 737-778 |
| 1P x 15C | LockFreeRing1024 | 460 | 445.1 | 0.97 | 436-469 |
| 8P x 1C | MutexQueue | 353 | 376.8 | 1.07 | 348-379 |
| 8P x 1C | TwoLockQueue | 1009 | 1018.8 | 1.01 | 998-1032 |
| 8P x 1C | LockFreeRing1024 | 429 | 411.3 | 0.96 | 394-432 |
| 15P x 1C | MutexQueue | 368 | 344.5 | 0.94 | 343-347 |
| 15P x 1C | TwoLockQueue | 994 | 989.9 | 1.00 | 962-996 |
| 15P x 1C | LockFreeRing1024 | 450 | 474.1 | 1.05 | 456-481 |

Also measured (not in Part 2's table):

- MutexLinkedQueue: 1x1 795, 2x2 960, 4x4 1131, 8x8 1206, 16x16 1310, 1x8 4257, 1x15 6666, 8x1 617, 15x1 598
- TwoLockQueueDeferred: 1x1 621, 2x2 723, 4x4 1259, 8x8 1142, 16x16 1159, 1x8 728, 1x15 795, 8x1 993, 15x1 1023
