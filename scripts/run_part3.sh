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
#   BIN          benchmark binary (default build/bench_queue; build/bench_queue_O3 -> tag -O3;
#                any other binary -> tag -bin<hash>)
#   GLIBC_TUNABLES is passed through. The Part 3 trim-off string tags -notrim; any other
#                value adds -gt<hash> so it can never share a file with the default
#   CELL_TIMEOUT seconds per benchmark invocation (default: none). An invocation that runs
#                out of time writes a TIMEOUT row for every variant it had not reported;
#                any other abnormal exit (crash, OOM kill) writes CRASH(<exit status>)
#   RESULTS_DIR  output directory (default results; the tests point it elsewhere)
#
# Output: <RESULTS_DIR>/<host>-<sha>-<payload>-n<N>[-<tag>].csv plus a .meta sidecar with
# the exact configuration. A chunk is skipped only when its file holds every expected row
# AND its sidecar matches this run's configuration, so an interrupted sweep resumes where
# it stopped and a different configuration never reuses another's file. --variant NAME
# adds -v<NAME> to the tag. Progress goes to <RESULTS_DIR>/<host>-run.log.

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
NOTRIM=glibc.malloc.trim_threshold=17179869184:glibc.malloc.top_pad=1073741824
RES=${RESULTS_DIR:-results}
host=$(hostname -s)
sha=$(git rev-parse --short HEAD)
git diff --quiet HEAD -- queue Makefile || sha="$sha-dirty"
short_hash() { printf '%s' "$1" | sha1sum | cut -c1-6; }
extra=() tag=""
[ -n "${ITERS:-}" ] && extra+=(--iters "$ITERS") && tag="$tag-iters$ITERS"
[ -n "${RUNS:-}" ]  && extra+=(--runs "$RUNS")   && tag="$tag-runs$RUNS"
case $BIN in
    build/bench_queue) ;;
    build/bench_queue_O3) tag="$tag-O3" ;;
    *) tag="$tag-bin$(short_hash "$BIN")" ;;
esac
[ "${SOLO:-0}" = 1 ] && tag="$tag-solo"
case ${GLIBC_TUNABLES:-} in
    "") ;;
    "$NOTRIM") tag="$tag-notrim" ;;
    *) tag="$tag-gt$(short_hash "$GLIBC_TUNABLES")" ;;
esac
[ "$nvariants" = 1 ] && tag="$tag-v$2"
mkdir -p "$RES"
log=$RES/$host-run.log
meta="bin=$BIN glibc_tunables=${GLIBC_TUNABLES:-} iters=${ITERS:-} runs=${RUNS:-} solo=${SOLO:-0} skip=${SKIP:-} variant=${variant_args[*]:-} sha=$sha"

skipped() { case " ${SKIP:-} " in *" $1@$2 "*) return 0 ;; esac; return 1; }

# Write a <status> row for every variant in $vs (or all five) that $tmp did not report.
missing_rows() {
    local status=$1 payload=$2 n=$3 m=$4 vs=$5 tmp=$6 v push=copy
    [ "$payload" = string-move ] && push=move
    [ "$payload" = int64 ] && n=8
    for v in $( [ -n "$vs" ] && echo "${vs#--variant }" || echo "$VARIANTS" ); do
        grep -q "^$v," "$tmp" && continue
        echo "$v,${payload%-move},$n,$push,${m%x*},${m#*x},nan,nan,nan,$status"
    done
}

chunk() {
    local payload=$1 n=$2 out mixes=0 m
    out=$RES/$host-$sha-$payload-n$n$tag.csv
    for m in $MIXES; do skipped "$m" "$n" || mixes=$((mixes + 1)); done
    local want=$((nvariants * mixes))
    if [ -f "$out" ] && [ "$(($(wc -l < "$out") - 1))" -eq "$want" ] \
       && [ "$(cat "$out.meta" 2>/dev/null)" = "$meta" ]; then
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
        local vs rc t0 tmp=$out.cell
        # TERM first so a timeout exits 124; KILL 10 s later only if TERM is ignored.
        local tcmd=(); [ -n "${CELL_TIMEOUT:-}" ] && tcmd=(timeout -s TERM -k 10 "$CELL_TIMEOUT")
        for vs in "${vsets[@]}"; do
            rc=0 t0=$SECONDS
            # shellcheck disable=SC2086  # $vs is "--variant NAME" or empty, split on purpose
            "${tcmd[@]}" "$BIN" --payload "$payload" "${nargs[@]}" --mix "$m" $vs "${extra[@]}" \
                > "$tmp" 2>/dev/null || rc=$?
            tail -n +2 "$tmp" >> "$out.part"
            if [ "$rc" = 0 ]; then
                :
            elif [ -n "${CELL_TIMEOUT:-}" ] && { [ "$rc" = 124 ] || { [ "$rc" = 137 ] \
                    && [ $((SECONDS - t0)) -ge "$CELL_TIMEOUT" ]; }; }; then
                missing_rows TIMEOUT "$payload" "$n" "$m" "$vs" "$tmp" >> "$out.part"
                echo "$(date -Is)   TIMEOUT after ${CELL_TIMEOUT}s in $m $vs" >> "$log"
            elif [ "$rc" = 1 ]; then
                echo "$(date -Is)   FAIL rows in $m $vs (kept in CSV)" >> "$log"
            else
                missing_rows "CRASH($rc)" "$payload" "$n" "$m" "$vs" "$tmp" >> "$out.part"
                echo "$(date -Is)   CRASH (exit $rc) in $m $vs" >> "$log"
            fi
        done
        rm -f "$tmp"
    done
    mv "$out.part" "$out"
    echo "$meta" > "$out.meta"
    echo "$(date -Is) done  $out" >> "$log"
}

case $mode in
    baseline) chunk int64 8 ;;
    array|string|string-move) for n in $SIZES; do chunk "$mode" "$n"; done ;;
    all) for p in array string string-move; do for n in $SIZES; do chunk "$p" "$n"; done; done ;;
    *) echo "unknown mode: $mode" >&2; exit 2 ;;
esac
