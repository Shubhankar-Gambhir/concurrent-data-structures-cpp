#!/usr/bin/env bash
# check_bench_wait.sh -- smoke test for the condition-variable benchmark (make bench-wait-smoke):
# each binary given prints one OK row, with a positive time, for every configuration that
# scripts/run_wait.sh measures, and rejects one whose mutex would not fit the held list.
set -u
cd "$(dirname "$0")/../.."
fails=0 rows=0
for b in "$@"; do
    while read -r c v d; do
        iters=20000; [ "$c" = handoff ] && iters=500
        out=$("$b" --case "$c" --variant "$v" --depth "$d" --iters $iters --runs 3 | tail -n +2)
        rows=$((rows + 1))
        if ! echo "$out" | awk -F, -v k="$c,$v,$d" \
                '{ ok = ($1 "," $2 "," $3 == k && $4 > 0 && $5 <= $4 && $4 <= $6 && $NF == "OK") }
                 END { exit !(NR == 1 && ok) }'; then
            echo "  FAIL $b $c $v $d: $out"; fails=$((fails + 1))
        fi
    done < <(bash scripts/run_wait.sh --list)
    if "$b" --case lock --variant ranked --depth 16 --iters 10 --runs 1 >/dev/null 2>&1; then
        echo "  FAIL $b accepted depth 16"; fails=$((fails + 1))
    fi
done
[ "$rows" -gt 0 ] || { echo "no configurations checked"; exit 1; }
[ "$fails" = 0 ] && echo "wait smoke OK ($rows rows)" || { echo "$fails FAILED"; exit 1; }
