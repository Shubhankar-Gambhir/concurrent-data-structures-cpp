#!/usr/bin/env bash
# run_wait.sh -- condition-variable benchmark: what a rank-checked wait costs and where the
# cost comes from (cases and variants: locking/benchmarks/bench_wait.cpp).
#
# Usage: scripts/run_wait.sh            run the sweep
#        scripts/run_wait.sh --list     print the configurations: "<case> <variant> <depth>"
#   builds  release (-O3 -DNDEBUG), checked (-O3), debug (-Og, checks on);
#           binaries <BIN_DIR>/bench_wait_<build>
# Every configuration runs in its own process, ROUNDS times. Each round visits all of them in
# a different (but repeatable) order, so machine drift is spread over all variants.
# Env: ROUNDS (default 7), RUNS / ITERS (override the benchmark's defaults), CPUS (default
#      0,2: two cores on one socket of the Xeon), BIN_DIR (build), RESULTS_DIR (results/locking)
#
# Output: <RESULTS_DIR>/<host>-<sha>-wait.csv, one row per process, prefixed round,build, and
#         a .meta sidecar with the options and the git blob hash of each source measured.

set -euo pipefail
cd "$(dirname "$0")/.."

configs() {
    local v d
    for d in 0 1 3 7 15; do
        for v in std ranked; do echo "lock $v $d"; done
        for v in native any any_ranked ranked_cv; do echo "timeout $v $d"; done
    done
    for d in 0 15; do
        for v in native any any_ranked ranked_cv; do echo "ready $v $d"; echo "handoff $v $d"; done
    done
    for v in native any ranked_cv; do echo "notify $v 0"; done
}
[ "${1:-}" = --list ] && { configs; exit; }

BIN_DIR=${BIN_DIR:-build}
RES=${RESULTS_DIR:-results/locking}
host=$(hostname -s)
sha=$(git rev-parse --short HEAD)
[ -z "$(git status --porcelain -- locking Makefile)" ] || sha="$sha-dirty"
mkdir -p "$RES"
out=$RES/$host-$sha-wait.csv
[ -e "$out" ] && { echo "$out exists" >&2; exit 1; }

extra=(--cpus "${CPUS:-0,2}")
[ -n "${RUNS:-}" ]  && extra+=(--runs "$RUNS")
[ -n "${ITERS:-}" ] && extra+=(--iters "$ITERS")

{ echo "rounds=${ROUNDS:-7} ${extra[*]}"
  git hash-object --no-filters locking/ranked_mutex.hpp locking/ranked_condition_variable.hpp \
      locking/benchmarks/bench_wait.cpp | paste -d' ' - <(printf '%s\n' ranked_mutex.hpp \
      ranked_condition_variable.hpp bench_wait.cpp); } > "$out.meta"
echo "round,build,case,variant,depth,median_ns,min_ns,max_ns,blocks,status" > "$out.part"
for round in $(seq "${ROUNDS:-7}"); do
    while read -r build c v d; do
        row=$("$BIN_DIR/bench_wait_$build" --case "$c" --variant "$v" --depth "$d" "${extra[@]}" \
              | tail -n +2) || true
        echo "$round,$build,${row:-$c,$v,$d,nan,nan,nan,nan,CRASH}" >> "$out.part"
    done < <(for b in release checked debug; do configs | sed "s/^/$b /"; done \
             | shuf --random-source=<(yes "$round"))
done
mv "$out.part" "$out"
echo "wrote $out"
