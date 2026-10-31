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

BIN=build/bench_queue
MIXES="1x1 2x2 4x4 8x8 16x16 1x8 8x1 1x15 15x1"
SIZES="8 64 256 512 1024 2048 4096"
host=$(hostname -s)
sha=$(git rev-parse --short HEAD)
git diff --quiet HEAD -- queue Makefile || sha="$sha-dirty"
extra=() tag=""
[ -n "${ITERS:-}" ] && extra+=(--iters "$ITERS") && tag="$tag-iters$ITERS"
[ -n "${RUNS:-}" ]  && extra+=(--runs "$RUNS")   && tag="$tag-runs$RUNS"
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
        "$BIN" --payload "$payload" "${nargs[@]}" --mix "$m" "${variant_args[@]}" "${extra[@]}" \
            | tail -n +2 >> "$out.part" \
            || echo "$(date -Is)   FAIL rows in $m (kept in CSV)" >> "$log"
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
