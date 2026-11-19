#!/usr/bin/env bash
# run_locking.sh -- lock-rank benchmark for the locking post: std::mutex vs ranked_mutex
# in MutexQueue and TwoLockQueue, one process per (build, mutex, variant, mix).
#
# Usage: scripts/run_locking.sh
#   builds   release (-O3 -DNDEBUG: std and ranked), checked (-O3: ranked),
#            debug (-Og, checks on: std and ranked); binaries <BIN_DIR>/bench_lock_<build>
#   mixes    1x1 4x4 16x16 15x1, int64_t payload
# Env:
#   ITERS, RUNS   override --iters/--runs (dry runs); tagged into the file name
#   CELL_TIMEOUT  seconds per invocation; an expired cell writes a TIMEOUT row, any other
#                 abnormal exit a CRASH(<exit status>) row
#   BIN_DIR       where the bench_lock_* binaries are (default build)
#   RESULTS_DIR   output directory (default results/locking)
#
# Output: <RESULTS_DIR>/<host>-<sha>-<build>[-<tag>].csv plus a .meta sidecar; a build
# whose file holds every expected row and whose sidecar matches is skipped (resume).

set -euo pipefail
cd "$(dirname "$0")/.."

BIN_DIR=${BIN_DIR:-build}
RES=${RESULTS_DIR:-results/locking}
VARIANTS="MutexQueue TwoLockQueue"
MIXES="1x1 4x4 16x16 15x1"
mutexes_for() { case $1 in checked) echo ranked ;; *) echo std ranked ;; esac; }

host=$(hostname -s)
sha=$(git rev-parse --short HEAD)
git diff --quiet HEAD -- queue locking Makefile || sha="$sha-dirty"
extra=() tag=""
[ -n "${ITERS:-}" ] && extra+=(--iters "$ITERS") && tag="$tag-iters$ITERS"
[ -n "${RUNS:-}" ]  && extra+=(--runs "$RUNS")   && tag="$tag-runs$RUNS"
mkdir -p "$RES"
log=$RES/$host-run.log
HEADER="variant,payload,n,push,producers,consumers,median_ns,min_ns,max_ns,status"

for build in release checked debug; do
    bin=$BIN_DIR/bench_lock_$build
    out=$RES/$host-$sha-$build$tag.csv
    meta="bin=$bin iters=${ITERS:-} runs=${RUNS:-} sha=$sha"
    set -- $(mutexes_for "$build") ; want=$(( $# * 2 * 4 ))
    if [ -f "$out" ] && [ "$(($(wc -l < "$out") - 1))" -eq "$want" ] \
       && [ "$(cat "$out.meta" 2>/dev/null)" = "$meta" ]; then
        echo "$(date -Is) skip $out (complete)" >> "$log"; continue
    fi
    echo "$(date -Is) start $out" >> "$log"
    echo "$HEADER" > "$out.part"
    tcmd=(); [ -n "${CELL_TIMEOUT:-}" ] && tcmd=(timeout -s TERM -k 10 "$CELL_TIMEOUT")
    for mutex in $(mutexes_for "$build"); do
        for v in $VARIANTS; do
            name=$v; [ "$mutex" = ranked ] && name=${v}Ranked
            for m in $MIXES; do
                rc=0 t0=$SECONDS
                "${tcmd[@]}" "$bin" --payload int64 --mutex "$mutex" --variant "$v" --mix "$m" \
                    "${extra[@]}" > "$out.cell" 2>/dev/null || rc=$?
                tail -n +2 "$out.cell" >> "$out.part"
                if [ "$rc" != 0 ] && ! grep -q "^$name," "$out.cell"; then
                    status="CRASH($rc)"
                    if [ -n "${CELL_TIMEOUT:-}" ] && { [ "$rc" = 124 ] || { [ "$rc" = 137 ] \
                            && [ $((SECONDS - t0)) -ge "$CELL_TIMEOUT" ]; }; }; then
                        status=TIMEOUT
                    fi
                    echo "$name,int64,8,copy,${m%x*},${m#*x},nan,nan,nan,$status" >> "$out.part"
                    echo "$(date -Is)   $status in $build $mutex $v $m" >> "$log"
                elif [ "$rc" != 0 ]; then
                    echo "$(date -Is)   FAIL row in $build $mutex $v $m (kept in CSV)" >> "$log"
                fi
            done
        done
    done
    rm -f "$out.cell"
    mv "$out.part" "$out"
    echo "$meta" > "$out.meta"
    echo "$(date -Is) done  $out" >> "$log"
done
