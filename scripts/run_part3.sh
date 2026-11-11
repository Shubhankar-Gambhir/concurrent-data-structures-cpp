#!/usr/bin/env bash
# run_part3.sh -- resumable Part 3 sweep: one CSV per (payload, n) chunk.
#
# Usage: scripts/run_part3.sh {baseline|array|string|string-move|all} [--variant NAME]
#   baseline     int64 payload (the Part 1/2 configuration, through the new harness)
#   all          array + string + string-move at every n
# Env:
#   ITERS, RUNS  override --iters/--runs (dry runs); the tag lands in the file name so a
#                dry run is never mistaken for a real chunk
#   SKIP         cells to leave out, e.g. "15x1@4096 8x1@4096" (ARM: backlog won't fit)
#   SIZES        payload sizes to run (default: all seven)
#   SOLO=1       run each variant in its own process, so glibc heap state left by one
#                variant cannot leak into the next (tag -solo)
#   BIN          benchmark binary (default build/bench_queue; build/bench_queue_O3 -> tag -O3)
#   GLIBC_TUNABLES is passed through; if it disables heap trimming the tag gets -notrim
#   CELL_TIMEOUT seconds per benchmark invocation (default: none). A killed invocation
#                writes a TIMEOUT row for every variant it had not reported yet, so a
#                stalled cell costs at most CELL_TIMEOUT instead of the whole run.
#
# Output: results/<host>-<sha>-<payload>-n<N>[-<tag>].csv; a chunk whose file already
# holds every expected row is skipped, so an interrupted sweep resumes where it stopped.
# Progress goes to results/<host>-run.log.

set -euo pipefail
cd "$(dirname "$0")/.."

usage="usage: run_part3.sh baseline|array|string|string-move|all [--variant NAME]"
mode=${1:?$usage}
shift
variant_args=("$@")
nvariants=5
[ "${1:-}" = "--variant" ] && nvariants=1

BIN=${BIN:-build/bench_queue}
MIXES="1x1 2x2 4x4 8x8 16x16 1x8 8x1 1x15 15x1"
SIZES=${SIZES:-"8 64 256 512 1024 2048 4096"}
VARIANTS="MutexQueue MutexLinkedQueue TwoLockQueue TwoLockQueueDeferred LockFreeRing1024"
host=$(hostname -s)
sha=$(git rev-parse --short HEAD)
git diff --quiet HEAD -- queue Makefile || sha="$sha-dirty"
extra=() tag=""
[ -n "${ITERS:-}" ] && extra+=(--iters "$ITERS") && tag="$tag-iters$ITERS"
[ -n "${RUNS:-}" ]  && extra+=(--runs "$RUNS")   && tag="$tag-runs$RUNS"
case $BIN in *_O3) tag="$tag-O3" ;; esac
[ "${SOLO:-0}" = 1 ] && tag="$tag-solo"
case ${GLIBC_TUNABLES:-} in *trim_threshold*) tag="$tag-notrim" ;; esac
mkdir -p results
log=results/$host-run.log

skipped() { case " ${SKIP:-} " in *" $1@$2 "*) return 0 ;; esac; return 1; }

chunk() {
    local payload=$1 n=$2 out mixes=0 m
    out=results/$host-$sha-$payload-n$n$tag.csv
    for m in $MIXES; do skipped "$m" "$n" || mixes=$((mixes + 1)); done
    local want=$((nvariants * mixes))
    if [ -f "$out" ] && [ "$(($(wc -l < "$out") - 1))" -eq "$want" ]; then
        echo "$(date -Is) skip $out (complete)" >> "$log"; return
    fi
    echo "$(date -Is) start $out" >> "$log"
    echo "variant,payload,n,push,producers,consumers,median_ns,min_ns,max_ns,status" > "$out.part"
    for m in $MIXES; do
        if skipped "$m" "$n"; then echo "$(date -Is)   skip cell $m@$n" >> "$log"; continue; fi
        local nargs=(); [ "$payload" = int64 ] || nargs=(--n "$n")
        local vsets=("${variant_args[*]}")
        if [ "${SOLO:-0}" = 1 ] && [ "$nvariants" = 5 ]; then
            vsets=(); for v in $VARIANTS; do vsets+=("--variant $v"); done
        fi
        local vs rc tmp=$out.cell
        local tcmd=(); [ -n "${CELL_TIMEOUT:-}" ] && tcmd=(timeout --signal=KILL "$CELL_TIMEOUT")
        for vs in "${vsets[@]}"; do
            rc=0
            # shellcheck disable=SC2086  # $vs is "--variant NAME" or empty, split on purpose
            "${tcmd[@]}" "$BIN" --payload "$payload" "${nargs[@]}" --mix "$m" $vs "${extra[@]}" \
                > "$tmp" || rc=$?
            tail -n +2 "$tmp" >> "$out.part"
            if [ "$rc" = 124 ] || [ "$rc" = 137 ]; then
                local v pl=${payload%-move} push=copy p=${m%x*} c=${m#*x}
                [ "$payload" = string-move ] && push=move
                for v in $( [ -n "$vs" ] && echo "${vs#--variant }" || echo "$VARIANTS" ); do
                    grep -q "^$v," "$tmp" && continue
                    echo "$v,$pl,$( [ "$payload" = int64 ] && echo 8 || echo "$n" ),$push,$p,$c,nan,nan,nan,TIMEOUT" >> "$out.part"
                done
                echo "$(date -Is)   TIMEOUT after ${CELL_TIMEOUT}s in $m $vs" >> "$log"
            elif [ "$rc" != 0 ]; then
                echo "$(date -Is)   FAIL rows in $m $vs (kept in CSV)" >> "$log"
            fi
        done
        rm -f "$tmp"
    done
    mv "$out.part" "$out"
    echo "$(date -Is) done  $out" >> "$log"
}

case $mode in
    baseline) chunk int64 8 ;;
    array|string|string-move) for n in $SIZES; do chunk "$mode" "$n"; done ;;
    all) for p in array string string-move; do for n in $SIZES; do chunk "$p" "$n"; done; done ;;
    *) echo "unknown mode: $mode" >&2; exit 2 ;;
esac
