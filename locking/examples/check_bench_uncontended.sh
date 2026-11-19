#!/usr/bin/env bash
# check_bench_uncontended.sh -- smoke test for the uncontended lock/unlock microbenchmark
# (make bench-uncontended-smoke): each binary given prints one OK row per (case, mutex)
# for cases flat and nested and mutexes std and ranked, each with a positive time.
set -u
fails=0
for b in "$@"; do
    out=$("$b" --iters 200000 --runs 3)
    for c in flat nested; do for m in std ranked; do
        if echo "$out" | grep -qE "^$c,$m,[0-9]+\.[0-9]+,[0-9.]+,[0-9.]+,OK$"; then echo "  ok   $b $c $m"
        else echo "  FAIL $b $c $m"; fails=$((fails + 1)); fi
    done; done
done
[ "$fails" = 0 ] && echo "uncontended smoke OK" || { echo "$fails FAILED"; exit 1; }
