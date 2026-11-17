**Xeon, string-move, 1P x 1C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 296.4 | 859.4 | 845.2 | 830.4 | **59.3** |
| 64 | 1297.8 | 1664.6 | 822.5 | 1013.6 | **272.3** |
| 256 | 2215.9 | 720.7 | 742.8 | 1051.0 | **118.8** |
| 512 | 2539.2 | 961.7 | 965.0 | 1224.1 | **249.3** |
| 1024 | 2298.9 | 1764.9 | 1778.0 | 1774.5 | **414.2** |
| 2048 | 2758.5 | 2534.7 | 2334.8 | 2708.4 | **458.1** |
| 4096 | 3513.1 | 2791.0 | 2895.5 | 2953.8 | **556.5** |

Source: xeongoldgc01-402083a-string-move-n1024.csv, xeongoldgc01-402083a-string-move-n2048.csv, xeongoldgc01-402083a-string-move-n256.csv, xeongoldgc01-402083a-string-move-n4096.csv, xeongoldgc01-402083a-string-move-n512.csv, xeongoldgc01-402083a-string-move-n64.csv, xeongoldgc01-402083a-string-move-n8.csv

**Xeon, string-move, 2P x 2C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 851.5 | 1211.1 | 734.7 | 834.9 | **426.3** |
| 64 | 1402.2 | 1339.7 | 912.3 | 922.3 | **465.0** |
| 256 | 2310.3 | 1353.0 | 1006.1 | 1076.3 | **467.4** |
| 512 | 2197.9 | 1334.3 | 1128.6 | 1194.2 | **503.4** |
| 1024 | 2372.7 | 1694.2 | 1558.8 | 1391.3 | **529.2** |
| 2048 | 2312.0 | 2958.1 | 2180.9 | 1572.8 | **1091.4** |
| 4096 | 2357.5 | 1629.0 | 4983.5 | 4963.6 | **1093.3** |

Source: xeongoldgc01-402083a-string-move-n1024.csv, xeongoldgc01-402083a-string-move-n2048.csv, xeongoldgc01-402083a-string-move-n256.csv, xeongoldgc01-402083a-string-move-n4096.csv, xeongoldgc01-402083a-string-move-n512.csv, xeongoldgc01-402083a-string-move-n64.csv, xeongoldgc01-402083a-string-move-n8.csv

**Xeon, string-move, 4P x 4C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 973.1 | 1466.1 | 1266.0 | 1164.9 | **505.2** |
| 64 | 1645.2 | 1591.4 | 1320.4 | 1202.9 | **498.7** |
| 256 | 2128.3 | 1708.6 | 1381.9 | 1206.9 | **481.7** |
| 512 | 2095.0 | 1856.4 | 1352.8 | 1180.4 | **490.5** |
| 1024 | 2220.9 | 1829.3 | 1487.2 | 1173.6 | **486.4** |
| 2048 | 2210.1 | 1872.0 | 3036.4 | 2223.4 | **638.9** |
| 4096 | 2273.5 | 1848.7 | 5796.3 | 1231.7 | **740.4** |

Source: xeongoldgc01-402083a-string-move-n1024.csv, xeongoldgc01-402083a-string-move-n2048.csv, xeongoldgc01-402083a-string-move-n256.csv, xeongoldgc01-402083a-string-move-n4096.csv, xeongoldgc01-402083a-string-move-n512.csv, xeongoldgc01-402083a-string-move-n64.csv, xeongoldgc01-402083a-string-move-n8.csv

**Xeon, string-move, 8P x 8C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 1019.0 | 1480.9 | 1325.4 | 1196.0 | **445.2** |
| 64 | 1827.6 | 1750.1 | 1420.6 | 1184.5 | **467.2** |
| 256 | 2257.6 | 1856.0 | 1502.4 | 1300.8 | **485.3** |
| 512 | 2248.8 | 1934.3 | 1518.6 | 1264.2 | **442.1** |
| 1024 | 2326.0 | 1928.2 | 1613.6 | 1251.4 | **450.4** |
| 2048 | 2386.5 | 1884.6 | 2587.7 | 2047.6 | **467.4** |
| 4096 | 2137.4 | 1802.6 | 5250.2 | 4758.7 | **426.3** |

Source: xeongoldgc01-402083a-string-move-n1024.csv, xeongoldgc01-402083a-string-move-n2048.csv, xeongoldgc01-402083a-string-move-n256.csv, xeongoldgc01-402083a-string-move-n4096.csv, xeongoldgc01-402083a-string-move-n512.csv, xeongoldgc01-402083a-string-move-n64.csv, xeongoldgc01-402083a-string-move-n8.csv

**Xeon, string-move, 16P x 16C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 987.5 | 1533.4 | 1351.0 | 1166.4 | **499.8** |
| 64 | 1825.5 | 1658.7 | 1474.1 | 1165.7 | **500.4** |
| 256 | 2284.4 | 2029.1 | 1488.5 | 1235.8 | **495.6** |
| 512 | 2418.8 | 1951.4 | 1488.7 | 1254.8 | **497.1** |
| 1024 | 2486.4 | 1870.6 | 1581.6 | 1342.9 | **492.7** |
| 2048 | 2465.2 | 2003.7 | 2831.7 | 2033.5 | **521.7** |
| 4096 | 2527.6 | 2002.3 | 9214.4 | 8244.4 | **518.1** |

Source: xeongoldgc01-402083a-string-move-n1024.csv, xeongoldgc01-402083a-string-move-n2048.csv, xeongoldgc01-402083a-string-move-n256.csv, xeongoldgc01-402083a-string-move-n4096.csv, xeongoldgc01-402083a-string-move-n512.csv, xeongoldgc01-402083a-string-move-n64.csv, xeongoldgc01-402083a-string-move-n8.csv

**Xeon, string-move, 1P x 8C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 3337.5 | 4765.9 | 772.5 | 752.2 | **407.2** |
| 64 | 5084.0 | 5684.3 | 1065.9 | 914.7 | **431.6** |
| 256 | 6026.3 | 5739.8 | 1455.3 | 1458.1 | **899.9** |
| 512 | 6142.8 | 6223.1 | 1555.7 | 1621.9 | **795.9** |
| 1024 | 6672.8 | 6558.5 | 1857.6 | 2067.2 | **413.7** |
| 2048 | 6873.1 | 6841.7 | 2197.6 | 2297.6 | **1002.6** |
| 4096 | 7698.0 | 7443.8 | 2366.9 | 2387.3 | **1182.2** |

Source: xeongoldgc01-402083a-string-move-n1024.csv, xeongoldgc01-402083a-string-move-n2048.csv, xeongoldgc01-402083a-string-move-n256.csv, xeongoldgc01-402083a-string-move-n4096.csv, xeongoldgc01-402083a-string-move-n512.csv, xeongoldgc01-402083a-string-move-n64.csv, xeongoldgc01-402083a-string-move-n8.csv

**Xeon, string-move, 8P x 1C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 535.6 | 690.5 | 991.5 | 1005.0 | **415.4** |
| 64 | 866.1 | 891.6 | 1017.6 | 976.6 | **412.9** |
| 256 | 1209.1 | 1105.0 | 814.5 | 758.6 | **405.3** |
| 512 | 1373.0 | 1145.8 | 846.5 | 868.6 | **402.3** |
| 1024 | 1758.3 | 1241.1 | 967.6 | 985.7 | **413.2** |
| 2048 | 2185.2 | 2828.0 | 2396.8 | 2027.1 | **400.2** |
| 4096 | 2473.5 | 5616.7 | 5554.6 | 5591.4 | **394.7** |

Source: xeongoldgc01-402083a-string-move-n1024.csv, xeongoldgc01-402083a-string-move-n2048.csv, xeongoldgc01-402083a-string-move-n256.csv, xeongoldgc01-402083a-string-move-n4096.csv, xeongoldgc01-402083a-string-move-n512.csv, xeongoldgc01-402083a-string-move-n64.csv, xeongoldgc01-402083a-string-move-n8.csv

**Xeon, string-move, 1P x 15C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 5181.3 | 7098.4 | 900.1 | 851.4 | **456.9** |
| 64 | 8474.6 | 8930.1 | 1184.3 | 1018.0 | **471.4** |
| 256 | 9478.5 | 8948.6 | 1483.0 | 1477.7 | **852.8** |
| 512 | 10432.5 | 9298.4 | 1469.3 | 1589.9 | **1060.4** |
| 1024 | 10689.5 | 10339.7 | 1966.2 | 2023.6 | **975.2** |
| 2048 | 11206.8 | 10849.3 | 2316.6 | 2382.6 | **1152.4** |
| 4096 | 12703.5 | 11673.4 | 2440.2 | 2459.3 | **1343.8** |

Source: xeongoldgc01-402083a-string-move-n1024.csv, xeongoldgc01-402083a-string-move-n2048.csv, xeongoldgc01-402083a-string-move-n256.csv, xeongoldgc01-402083a-string-move-n4096.csv, xeongoldgc01-402083a-string-move-n512.csv, xeongoldgc01-402083a-string-move-n64.csv, xeongoldgc01-402083a-string-move-n8.csv

**Xeon, string-move, 15P x 1C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 632.8 | 656.7 | 1019.5 | 1007.1 | **458.4** |
| 64 | 889.9 | 872.3 | 1023.0 | 998.4 | **446.8** |
| 256 | 1064.0 | 910.2 | 851.0 | **846.0** | 905.5 |
| 512 | 1276.1 | 1077.2 | 905.0 | 936.1 | **829.7** |
| 1024 | 1660.4 | 1182.6 | 905.4 | 895.9 | **804.2** |
| 2048 | 2271.8 | 3213.3 | 962.4 | 2979.4 | **580.4** |
| 4096 | 2884.3 | 10141.7 | 6020.8 | 9900.7 | **455.5** |

Source: xeongoldgc01-402083a-string-move-n1024.csv, xeongoldgc01-402083a-string-move-n2048.csv, xeongoldgc01-402083a-string-move-n256.csv, xeongoldgc01-402083a-string-move-n4096.csv, xeongoldgc01-402083a-string-move-n512.csv, xeongoldgc01-402083a-string-move-n64.csv, xeongoldgc01-402083a-string-move-n8.csv
