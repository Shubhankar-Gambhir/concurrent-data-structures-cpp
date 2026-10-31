#!/usr/bin/env bash
# perf_fanin.sh -- page faults, dTLB misses and cache misses for the large-N fan-in cells.
#
# Unbounded queues build a backlog in fan-in mixes (producers outrun the one consumer);
# at N = 4096 that is tens of GB of freshly touched memory. This records how much of the
# fan-in cost is page faults rather than copy placement. Array payload, mixes 8x1 and
# 15x1, N in {1024, 2048, 4096}, all five variants, one timed run each.
#
# Counters cover the whole process (warmup + timed run), so they are reported per item
# pushed across both trials. Env ITERS overrides --iters (dry runs).
#
# Output: results/<host>-<sha>-perf-fanin.csv

set -euo pipefail
cd "$(dirname "$0")/.."

BIN=build/bench_queue
VARIANTS="MutexQueue MutexLinkedQueue TwoLockQueue TwoLockQueueDeferred LockFreeRing1024"
iters=${ITERS:-1000000}
host=$(hostname -s)
sha=$(git rev-parse --short HEAD)
out=results/$host-$sha-perf-fanin${ITERS:+-iters$ITERS}.csv
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

echo "variant,n,mix,page_faults_per_item,dtlb_misses_per_item,cache_misses_per_item,ns_per_item,status" > "$out"
for n in 1024 2048 4096; do
    for mix in 8x1 15x1; do
        for v in $VARIANTS; do
            perf stat -x, -e page-faults,dTLB-load-misses,cache-misses -o "$tmp/perf" -- \
                "$BIN" --payload array --n "$n" --mix "$mix" --variant "$v" --iters "$iters" --runs 1 \
                > "$tmp/csv" || true
            items=$(( ${mix%x*} * iters * 2 ))   # warmup + one timed run
            row=$(tail -1 "$tmp/csv")
            awk -F, -v v="$v" -v n="$n" -v mix="$mix" -v items="$items" \
                -v ns="$(echo "$row" | cut -d, -f7)" -v st="$(echo "$row" | cut -d, -f10)" '
                $3 == "page-faults"      { pf = $1 }
                $3 == "dTLB-load-misses" { tlb = $1 }
                $3 == "cache-misses"     { cm = $1 }
                END { printf "%s,%s,%s,%.4f,%.4f,%.4f,%s,%s\n", v, n, mix,
                             pf / items, tlb / items, cm / items, ns, st }' "$tmp/perf" >> "$out"
        done
    done
done
echo "wrote $out"
