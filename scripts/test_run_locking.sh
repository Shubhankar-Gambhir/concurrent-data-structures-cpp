#!/usr/bin/env bash
# test_run_locking.sh -- tests for run_locking.sh row counts, file naming and resume,
# using scripts/testdata/stub_bench.sh as all three bench_lock_* binaries.
# Run: bash scripts/test_run_locking.sh
set -uo pipefail
cd "$(dirname "$0")/.."
fails=0
check() { if eval "$2"; then echo "  ok   $1"; else echo "  FAIL $1"; fails=$((fails + 1)); fi; }
rows() { echo $(( $(wc -l < "$1") - 1 )); }

B=$(mktemp -d); R=$(mktemp -d)
for b in release checked debug; do cp scripts/testdata/stub_bench.sh "$B/bench_lock_$b"; done
run() { BIN_DIR=$B RESULTS_DIR=$R scripts/run_locking.sh > /dev/null 2>&1; }

run
check "release CSV has 16 rows (2 mutexes x 2 variants x 4 mixes)" '[ "$(rows $R/*-release.csv)" = 16 ]'
check "checked CSV has 8 rows (ranked only)" '[ "$(rows $R/*-checked.csv)" = 8 ]'
check "debug CSV has 16 rows" '[ "$(rows $R/*-debug.csv)" = 16 ]'
check "each CSV has a .meta sidecar" '[ "$(ls $R/*.csv.meta | wc -l)" = 3 ]'
run
check "an identical rerun skips all three builds" '[ "$(grep -c "skip .*(complete)" $R/*-run.log)" = 3 ]'
ITERS=5 run
check "a different config writes new files" '[ "$(ls $R/*.csv | wc -l)" = 6 ]'

echo; [ $fails = 0 ] && echo "ALL PASS" || echo "$fails FAILED"
exit $(( fails > 0 ))
