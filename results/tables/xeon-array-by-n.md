**Xeon, array, 1P x 1C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 217.4 | 852.2 | 689.7 | 719.1 | **84.2** |
| 64 | 283.1 | 1298.7 | 800.7 | 829.1 | **23.1** |
| 256 | 559.4 | 570.8 | 566.5 | 587.7 | **43.4** |
| 512 | 1301.9 | 1180.9 | 1104.2 | 1120.1 | **392.5** |
| 1024 | 1569.8 | 1696.8 | 1643.0 | 1635.0 | **614.1** |
| 2048 | 2638.7 | 2081.2 | 2365.3 | 2325.7 | **433.2** |
| 4096 | 3956.1 | 3474.2 | 2077.6 | 2046.2 | **763.6** |

Source: xeongoldgc01-402083a-array-n1024.csv, xeongoldgc01-402083a-array-n2048.csv, xeongoldgc01-402083a-array-n256.csv, xeongoldgc01-402083a-array-n4096.csv, xeongoldgc01-402083a-array-n512.csv, xeongoldgc01-402083a-array-n64.csv, xeongoldgc01-402083a-array-n8.csv

**Xeon, array, 2P x 2C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 525.2 | 993.2 | 618.7 | 699.9 | **305.4** |
| 64 | 845.5 | 1240.3 | 710.3 | 810.0 | **373.0** |
| 256 | 1477.7 | 939.4 | 744.2 | 824.2 | **393.5** |
| 512 | 2230.4 | 1245.1 | 1049.6 | 1094.4 | **406.7** |
| 1024 | 2508.4 | 1694.3 | 1736.0 | 1772.5 | **467.1** |
| 2048 | 3201.5 | 1886.9 | 3251.3 | 3120.0 | **552.1** |
| 4096 | 5212.7 | 2294.9 | 6065.1 | 5617.1 | **607.1** |

Source: xeongoldgc01-402083a-array-n1024.csv, xeongoldgc01-402083a-array-n2048.csv, xeongoldgc01-402083a-array-n256.csv, xeongoldgc01-402083a-array-n4096.csv, xeongoldgc01-402083a-array-n512.csv, xeongoldgc01-402083a-array-n64.csv, xeongoldgc01-402083a-array-n8.csv

**Xeon, array, 4P x 4C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 530.4 | 1139.9 | 1199.8 | 1166.1 | **344.5** |
| 64 | 1053.3 | 1517.4 | 1218.1 | 1198.5 | **478.4** |
| 256 | 2040.3 | 1586.9 | 1220.7 | 1160.3 | **476.1** |
| 512 | 2895.8 | 1842.2 | 1316.8 | 1110.8 | **442.9** |
| 1024 | 3109.4 | 1852.2 | 1655.3 | 1191.7 | **488.6** |
| 2048 | 3580.7 | 2314.2 | 3538.9 | 1305.8 | **415.5** |
| 4096 | 4010.8 | 2537.3 | 6506.7 | 1272.9 | **495.6** |

Source: xeongoldgc01-402083a-array-n1024.csv, xeongoldgc01-402083a-array-n2048.csv, xeongoldgc01-402083a-array-n256.csv, xeongoldgc01-402083a-array-n4096.csv, xeongoldgc01-402083a-array-n512.csv, xeongoldgc01-402083a-array-n64.csv, xeongoldgc01-402083a-array-n8.csv

**Xeon, array, 8P x 8C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 542.8 | 1216.0 | 1231.8 | 1179.2 | **461.0** |
| 64 | 1046.9 | 1611.1 | 1389.9 | 1229.5 | **431.3** |
| 256 | 1822.0 | 1665.4 | 1436.0 | 1218.9 | **446.7** |
| 512 | 2815.0 | 1837.6 | 1476.6 | 1179.8 | **421.5** |
| 1024 | 3075.9 | 1998.7 | 1622.8 | 1203.9 | **448.9** |
| 2048 | 3540.9 | 2154.3 | 2297.8 | 1440.9 | **553.3** |
| 4096 | 4244.9 | 2457.9 | 6145.4 | 1415.1 | **555.8** |

Source: xeongoldgc01-402083a-array-n1024.csv, xeongoldgc01-402083a-array-n2048.csv, xeongoldgc01-402083a-array-n256.csv, xeongoldgc01-402083a-array-n4096.csv, xeongoldgc01-402083a-array-n512.csv, xeongoldgc01-402083a-array-n64.csv, xeongoldgc01-402083a-array-n8.csv

**Xeon, array, 16P x 16C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 652.8 | 1230.8 | 1211.7 | 1161.4 | **480.6** |
| 64 | 1124.1 | 1414.3 | 1395.4 | 1171.8 | **531.4** |
| 256 | 1835.8 | 1589.5 | 1397.5 | 1247.1 | **493.8** |
| 512 | 2746.4 | 1732.9 | 1456.6 | 1174.5 | **458.9** |
| 1024 | 3079.5 | 1947.9 | 1555.8 | 1103.3 | **506.1** |
| 2048 | 3563.2 | 2362.0 | 2198.0 | 1653.3 | **504.0** |
| 4096 | 6767.2 | 2704.5 | 9787.1 | 1357.0 | **627.1** |

Source: xeongoldgc01-402083a-array-n1024.csv, xeongoldgc01-402083a-array-n2048.csv, xeongoldgc01-402083a-array-n256.csv, xeongoldgc01-402083a-array-n4096.csv, xeongoldgc01-402083a-array-n512.csv, xeongoldgc01-402083a-array-n64.csv, xeongoldgc01-402083a-array-n8.csv

**Xeon, array, 1P x 8C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 2042.0 | 4156.1 | 646.5 | 708.1 | **423.6** |
| 64 | 3923.5 | 4797.3 | 729.6 | 749.0 | **341.1** |
| 256 | 5392.8 | 5278.6 | 1326.9 | 1342.8 | **354.7** |
| 512 | 7234.9 | 6746.8 | 1430.5 | 1462.9 | **366.2** |
| 1024 | 8031.1 | 7366.5 | 1530.2 | 1749.0 | **742.3** |
| 2048 | 7963.8 | 7891.3 | 1863.9 | 1980.8 | **686.7** |
| 4096 | 9027.0 | 8442.3 | 2054.9 | 2348.7 | **1026.1** |

Source: xeongoldgc01-402083a-array-n1024.csv, xeongoldgc01-402083a-array-n2048.csv, xeongoldgc01-402083a-array-n256.csv, xeongoldgc01-402083a-array-n4096.csv, xeongoldgc01-402083a-array-n512.csv, xeongoldgc01-402083a-array-n64.csv, xeongoldgc01-402083a-array-n8.csv

**Xeon, array, 8P x 1C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | **357.9** | 612.3 | 988.4 | 1037.0 | 405.9 |
| 64 | 611.6 | 730.6 | 1006.8 | 1044.0 | **444.9** |
| 256 | 951.1 | 834.6 | 998.5 | 1008.2 | **442.6** |
| 512 | 1762.8 | 863.4 | 1018.4 | 975.9 | **427.9** |
| 1024 | 3007.3 | 1368.0 | 1076.9 | 1050.4 | **443.8** |
| 2048 | 6679.6 | 2892.3 | 1184.4 | 1160.2 | **435.0** |
| 4096 | 12908.4 | 5775.4 | 5736.9 | 5776.9 | **652.9** |

Source: xeongoldgc01-402083a-array-n1024.csv, xeongoldgc01-402083a-array-n2048.csv, xeongoldgc01-402083a-array-n256.csv, xeongoldgc01-402083a-array-n4096.csv, xeongoldgc01-402083a-array-n512.csv, xeongoldgc01-402083a-array-n64.csv, xeongoldgc01-402083a-array-n8.csv

**Xeon, array, 1P x 15C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 3251.9 | 6538.1 | 729.7 | 781.4 | **463.2** |
| 64 | 5542.3 | 7171.2 | 881.5 | 872.7 | **557.1** |
| 256 | 8652.4 | 8838.7 | 1357.9 | 1371.7 | **414.1** |
| 512 | 11886.5 | 11149.6 | 1394.0 | 1515.2 | **568.7** |
| 1024 | 12211.8 | 11522.2 | 1622.0 | 1792.7 | **467.1** |
| 2048 | 12573.2 | 12022.0 | 1837.3 | 1941.1 | **786.7** |
| 4096 | 13843.7 | 13680.4 | 1994.2 | 2192.5 | **1124.5** |

Source: xeongoldgc01-402083a-array-n1024.csv, xeongoldgc01-402083a-array-n2048.csv, xeongoldgc01-402083a-array-n256.csv, xeongoldgc01-402083a-array-n4096.csv, xeongoldgc01-402083a-array-n512.csv, xeongoldgc01-402083a-array-n64.csv, xeongoldgc01-402083a-array-n8.csv

**Xeon, array, 15P x 1C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | **367.0** | 607.7 | 1068.6 | 1012.6 | 474.5 |
| 64 | 648.0 | 654.3 | 1029.7 | 986.5 | **485.7** |
| 256 | 1179.6 | 771.9 | 1008.0 | 1013.4 | **486.1** |
| 512 | 1813.3 | 962.2 | 1031.4 | 986.3 | **450.7** |
| 1024 | 3407.3 | 1468.9 | 1249.3 | 1188.9 | **553.0** |
| 2048 | 6880.7 | 4186.2 | 1121.9 | 1044.3 | **622.0** |
| 4096 | 13795.3 | 10180.8 | 10260.1 | 10256.9 | **971.2** |

Source: xeongoldgc01-402083a-array-n1024.csv, xeongoldgc01-402083a-array-n2048.csv, xeongoldgc01-402083a-array-n256.csv, xeongoldgc01-402083a-array-n4096.csv, xeongoldgc01-402083a-array-n512.csv, xeongoldgc01-402083a-array-n64.csv, xeongoldgc01-402083a-array-n8.csv
