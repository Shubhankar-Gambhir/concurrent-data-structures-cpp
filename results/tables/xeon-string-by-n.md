**Xeon, string, 1P x 1C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 314.9 | 1089.3 | 907.6 | 818.2 | **61.2** |
| 64 | 679.8 | 1548.9 | 1200.5 | 1210.3 | **285.7** |
| 256 | 725.7 | 1081.1 | 1104.3 | 1050.8 | **271.9** |
| 512 | 1066.5 | 1167.8 | 1314.7 | 1697.3 | **366.2** |
| 1024 | 1484.0 | 1930.6 | 1864.5 | 1900.6 | **464.4** |
| 2048 | 2302.3 | 2987.8 | 3035.7 | 2917.9 | **585.4** |
| 4096 | 2339.8 | 3134.4 | 3668.9 | 3138.2 | **695.3** |

Source: xeongoldgc01-402083a-string-n1024.csv, xeongoldgc01-402083a-string-n2048.csv, xeongoldgc01-402083a-string-n256.csv, xeongoldgc01-402083a-string-n4096.csv, xeongoldgc01-402083a-string-n512.csv, xeongoldgc01-402083a-string-n64.csv, xeongoldgc01-402083a-string-n8.csv

**Xeon, string, 2P x 2C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 965.3 | 1260.3 | 693.3 | 791.3 | **433.1** |
| 64 | 1451.3 | 1342.0 | 957.7 | 979.9 | **430.4** |
| 256 | 1454.4 | 1411.9 | 1101.5 | 1121.9 | **443.9** |
| 512 | 1816.7 | 1453.2 | 1197.7 | 1262.5 | **427.5** |
| 1024 | 2261.4 | 1837.9 | 1464.9 | 1333.0 | **547.1** |
| 2048 | 2575.5 | 2347.9 | 2772.4 | 1763.2 | **636.3** |
| 4096 | 2684.0 | 1840.8 | 5348.6 | 3510.9 | **724.5** |

Source: xeongoldgc01-402083a-string-n1024.csv, xeongoldgc01-402083a-string-n2048.csv, xeongoldgc01-402083a-string-n256.csv, xeongoldgc01-402083a-string-n4096.csv, xeongoldgc01-402083a-string-n512.csv, xeongoldgc01-402083a-string-n64.csv, xeongoldgc01-402083a-string-n8.csv

**Xeon, string, 4P x 4C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 1088.8 | 1493.0 | 1240.7 | 1219.2 | **522.0** |
| 64 | 2071.5 | 1697.7 | 1381.2 | 1224.0 | **458.3** |
| 256 | 2532.5 | 1869.2 | 1383.7 | 1238.5 | **495.2** |
| 512 | 2619.8 | 1744.6 | 1452.6 | 1180.6 | **493.9** |
| 1024 | 2752.8 | 1826.1 | 1442.2 | 1193.7 | **479.7** |
| 2048 | 2779.0 | 1763.6 | 2638.2 | 1263.2 | **496.5** |
| 4096 | 2925.9 | 1791.9 | 5534.7 | 1327.6 | **471.9** |

Source: xeongoldgc01-402083a-string-n1024.csv, xeongoldgc01-402083a-string-n2048.csv, xeongoldgc01-402083a-string-n256.csv, xeongoldgc01-402083a-string-n4096.csv, xeongoldgc01-402083a-string-n512.csv, xeongoldgc01-402083a-string-n64.csv, xeongoldgc01-402083a-string-n8.csv

**Xeon, string, 8P x 8C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 1197.9 | 1625.7 | 1345.6 | 1188.2 | **457.7** |
| 64 | 2087.8 | 1808.3 | 1455.9 | 1232.2 | **471.5** |
| 256 | 2632.9 | 1733.6 | 1494.5 | 1275.9 | **451.1** |
| 512 | 2717.5 | 1782.8 | 1544.2 | 1324.1 | **477.4** |
| 1024 | 2876.9 | 1893.9 | 1562.7 | 1306.8 | **504.0** |
| 2048 | 3001.0 | 1798.9 | 2682.8 | 1629.3 | **510.4** |
| 4096 | 2780.0 | 1831.5 | 5096.1 | 5038.1 | **525.6** |

Source: xeongoldgc01-402083a-string-n1024.csv, xeongoldgc01-402083a-string-n2048.csv, xeongoldgc01-402083a-string-n256.csv, xeongoldgc01-402083a-string-n4096.csv, xeongoldgc01-402083a-string-n512.csv, xeongoldgc01-402083a-string-n64.csv, xeongoldgc01-402083a-string-n8.csv

**Xeon, string, 16P x 16C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 1134.0 | 1583.7 | 1386.9 | 1173.3 | **503.1** |
| 64 | 2147.7 | 1694.5 | 1458.1 | 1206.9 | **495.9** |
| 256 | 2739.4 | 1935.1 | 1530.5 | 1308.5 | **500.6** |
| 512 | 2786.5 | 1923.0 | 1466.6 | 1239.3 | **511.4** |
| 1024 | 2961.4 | 1921.0 | 1540.4 | 1308.5 | **541.6** |
| 2048 | 3165.9 | 2010.0 | 2638.8 | 2000.3 | **535.8** |
| 4096 | 3432.4 | 2319.9 | 8941.7 | 8835.6 | **545.1** |

Source: xeongoldgc01-402083a-string-n1024.csv, xeongoldgc01-402083a-string-n2048.csv, xeongoldgc01-402083a-string-n256.csv, xeongoldgc01-402083a-string-n4096.csv, xeongoldgc01-402083a-string-n512.csv, xeongoldgc01-402083a-string-n64.csv, xeongoldgc01-402083a-string-n8.csv

**Xeon, string, 1P x 8C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 3367.1 | 4943.6 | 801.0 | 774.1 | **420.2** |
| 64 | 6104.4 | 6074.6 | 1132.3 | 982.8 | **406.6** |
| 256 | 6039.9 | 6396.9 | 1538.9 | 1623.0 | **468.9** |
| 512 | 6274.4 | 6661.5 | 1640.4 | 1653.2 | **429.6** |
| 1024 | 6527.9 | 7156.5 | 1984.4 | 2064.6 | **883.4** |
| 2048 | 7456.4 | 7575.4 | 2662.3 | 2654.5 | **417.3** |
| 4096 | 7780.1 | 7936.8 | 2732.8 | 2718.0 | **1287.9** |

Source: xeongoldgc01-402083a-string-n1024.csv, xeongoldgc01-402083a-string-n2048.csv, xeongoldgc01-402083a-string-n256.csv, xeongoldgc01-402083a-string-n4096.csv, xeongoldgc01-402083a-string-n512.csv, xeongoldgc01-402083a-string-n64.csv, xeongoldgc01-402083a-string-n8.csv

**Xeon, string, 8P x 1C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 653.8 | 664.8 | 1025.2 | 1029.3 | **408.7** |
| 64 | 1101.8 | 1040.3 | 1030.3 | 1011.4 | **380.2** |
| 256 | 1112.5 | 1108.8 | 950.6 | 958.6 | **360.8** |
| 512 | 1782.6 | 1211.0 | 967.9 | 1012.0 | **365.8** |
| 1024 | 3148.7 | 1307.4 | 873.1 | 884.7 | **723.1** |
| 2048 | 5827.1 | 1820.1 | 1310.8 | 1320.2 | **307.2** |
| 4096 | 11018.5 | 3319.3 | 1699.9 | 2805.3 | **696.9** |

Source: xeongoldgc01-402083a-string-n1024.csv, xeongoldgc01-402083a-string-n2048.csv, xeongoldgc01-402083a-string-n256.csv, xeongoldgc01-402083a-string-n4096.csv, xeongoldgc01-402083a-string-n512.csv, xeongoldgc01-402083a-string-n64.csv, xeongoldgc01-402083a-string-n8.csv

**Xeon, string, 1P x 15C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 6108.7 | 7803.0 | 901.4 | 877.5 | **763.0** |
| 64 | 9135.8 | 9981.7 | 1221.7 | 1077.0 | **477.5** |
| 256 | 9686.2 | 10089.0 | 1589.7 | 1752.3 | **802.7** |
| 512 | 9949.4 | 10378.2 | 1631.6 | 1662.4 | **818.6** |
| 1024 | 10850.0 | 11083.5 | 2053.0 | 2013.2 | **1199.5** |
| 2048 | 12170.2 | 11544.8 | 2626.3 | 2660.9 | **1096.6** |
| 4096 | 12888.0 | 12707.5 | 2714.9 | 2779.2 | **1457.9** |

Source: xeongoldgc01-402083a-string-n1024.csv, xeongoldgc01-402083a-string-n2048.csv, xeongoldgc01-402083a-string-n256.csv, xeongoldgc01-402083a-string-n4096.csv, xeongoldgc01-402083a-string-n512.csv, xeongoldgc01-402083a-string-n64.csv, xeongoldgc01-402083a-string-n8.csv

**Xeon, string, 15P x 1C (ns/item, median)**

| n (bytes) | MutexQueue | MutexLinkedQueue | TwoLockQueue | TwoLockQueueDeferred | LockFreeRing1024 |
|---|---|---|---|---|---|
| 8 | 663.5 | 615.0 | 1050.4 | 981.9 | **473.6** |
| 64 | 1188.3 | 996.4 | 985.8 | 1005.2 | **411.0** |
| 256 | 1491.4 | 1148.3 | 978.7 | 990.2 | **814.9** |
| 512 | 1892.2 | 1231.0 | 981.8 | 1000.6 | **810.8** |
| 1024 | 3362.4 | 1198.8 | 1015.0 | 987.8 | **801.5** |
| 2048 | 6389.4 | 1627.3 | 1332.1 | 1338.6 | **809.2** |
| 4096 | 12654.8 | 2712.5 | 2835.4 | 2645.0 | **786.5** |

Source: xeongoldgc01-402083a-string-n1024.csv, xeongoldgc01-402083a-string-n2048.csv, xeongoldgc01-402083a-string-n256.csv, xeongoldgc01-402083a-string-n4096.csv, xeongoldgc01-402083a-string-n512.csv, xeongoldgc01-402083a-string-n64.csv, xeongoldgc01-402083a-string-n8.csv
