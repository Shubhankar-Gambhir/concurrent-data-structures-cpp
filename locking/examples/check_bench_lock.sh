#!/usr/bin/env bash
# check_bench_lock.sh -- smoke test for bench_queue --mutex (make bench-lock-smoke).
# For each benchmark binary given: both ranked variants run and report ...Ranked rows,
# std still reports the plain name, and a variant with no ranked form is rejected (exit 2).
set -u
fails=0
check() { if eval "$2"; then echo "  ok   $1"; else echo "  FAIL $1"; fails=$((fails + 1)); fi; }
TINY="--payload int64 --iters 2000 --runs 1"

for b in "$@"; do
    for v in MutexQueue TwoLockQueue; do
        out=$("$b" $TINY --mutex ranked --variant "$v" --mix 4x4)
        check "$b ranked $v" 'echo "$out" | grep -q "^${v}Ranked,int64,8,copy,4,4,.*,OK$"'
    done
    out=$("$b" $TINY --mutex std --variant MutexQueue --mix 1x1)
    check "$b std MutexQueue" 'echo "$out" | grep -q "^MutexQueue,int64,8,copy,1,1,.*,OK$"'
    "$b" $TINY --mutex ranked --variant LockFreeRing1024 --mix 1x1 > /dev/null 2>&1
    rc=$?
    check "$b rejects LockFreeRing1024 with --mutex ranked" '[ "$rc" = 2 ]'
done

[ "$fails" = 0 ] && echo "lock smoke OK" || { echo "$fails FAILED"; exit 1; }
