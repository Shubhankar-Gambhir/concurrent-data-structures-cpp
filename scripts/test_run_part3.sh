#!/usr/bin/env bash
# test_run_part3.sh -- tests for run_part3.sh file naming, resume and exit-status
# handling, using scripts/testdata/stub_bench.sh in place of the real benchmark.
# Run: bash scripts/test_run_part3.sh
set -uo pipefail
cd "$(dirname "$0")/.."
STUB=$PWD/scripts/testdata/stub_bench.sh
fails=0
check() { if eval "$2"; then echo "  ok   $1"; else echo "  FAIL $1"; fails=$((fails + 1)); fi; }
run() { RESULTS_DIR=$R BIN=$STUB SIZES=8 SKIP="${SKIP:-}" scripts/run_part3.sh "$@" > /dev/null 2>&1; }
ONLY_1x1="2x2@8 4x4@8 8x8@8 16x16@8 1x8@8 8x1@8 1x15@8 15x1@8"
rows() { echo $(( $(wc -l < "$1") - 1 )); }

R=$(mktemp -d)
run array
full=$(ls $R/*array-n8*.csv | head -1)
check "full chunk has 45 rows" '[ "$(rows "$full")" = 45 ]'
run array --variant TwoLockQueue
check "--variant run leaves the full chunk intact" '[ "$(rows "$full")" = 45 ]'
check "--variant run writes its own file" 'ls $R/*array-n8*TwoLockQueue*.csv >/dev/null 2>&1'
run array --variant LockFreeRing1024
check "a second --variant is measured, not skipped" 'ls $R/*array-n8*LockFreeRing1024*.csv >/dev/null 2>&1'

R=$(mktemp -d)
run array; run array
check "an identical rerun resumes (skips the complete chunk)" 'grep -q "skip .*array-n8.*\.csv (complete)" $R/*-run.log'
ITERS=5 run array
check "a different config does not reuse the chunk" '[ "$(ls $R/*array-n8*.csv | wc -l)" = 2 ]'

R=$(mktemp -d)
run array
GLIBC_TUNABLES=glibc.malloc.tcache_count=0 run array
check "other GLIBC_TUNABLES get a separate file" '[ "$(ls $R/*array-n8*.csv | wc -l)" = 2 ]'
cp $STUB $R/bench-O3; GLIBC_TUNABLES= RESULTS_DIR=$R BIN=$R/bench-O3 SIZES=8 scripts/run_part3.sh array >/dev/null 2>&1
check "a different BIN gets a separate file" '[ "$(ls $R/*array-n8*.csv | wc -l)" = 3 ]'
check "every chunk has a sidecar recording its config" '[ "$(ls $R/*array-n8*.csv.meta | wc -l)" = 3 ]'

R=$(mktemp -d)
SKIP=$ONLY_1x1 STUB_MODE=sigkill run array
f=$(ls $R/*array-n8*.csv)
check "SIGKILL without CELL_TIMEOUT is CRASH(137), not TIMEOUT" 'grep -q ",CRASH(137)$" "$f" && ! grep -q TIMEOUT "$f"'

R=$(mktemp -d)
SKIP=$ONLY_1x1 STUB_MODE=sleep CELL_TIMEOUT=1 run array
f=$(ls $R/*array-n8*.csv)
check "CELL_TIMEOUT expiry is TIMEOUT for all 5 variants" '[ "$(grep -c ",TIMEOUT$" "$f")" = 5 ]'

R=$(mktemp -d)
SKIP=$ONLY_1x1 STUB_MODE=abort run array --variant TwoLockQueue
f=$(ls $R/*array-n8*.csv)
check "abort (134) writes a CRASH(134) row" 'grep -q "^TwoLockQueue,array,8,copy,1,1,nan,nan,nan,CRASH(134)$" "$f"'

echo; [ $fails = 0 ] && echo "ALL PASS" || echo "$fails FAILED"
exit $(( fails > 0 ))
