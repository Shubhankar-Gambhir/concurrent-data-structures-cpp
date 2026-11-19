#!/usr/bin/env bash
# check_codegen.sh -- codegen claims the locking post makes (make codegen-locking):
#   1. with NDEBUG, with_ranked compiles to the same instructions as with_std, at -O2
#      and -O3 (local label names aside)
#   2. in a checked -O3 build, ranked_mutex's per-thread list costs no lazy-init guard
#      on every lock (no _ZGV guard variable referenced)
set -u
cd "$(dirname "$0")/../.."
CXX=${CXX:-g++}
SRC=locking/examples/codegen_probe.cpp
FLAGS="-std=c++17 -falign-functions=64 -falign-loops=64"
fails=0
check() { if eval "$2"; then echo "  ok   $1"; else echo "  FAIL $1"; fails=$((fails + 1)); fi; }
body() {  # instructions of function $2 in assembly file $1, local labels normalised
    awk -v f="$2" '$0 ~ "^"f":" {on=1; next} on && /^[^ \t.]/ {on=0} on && /^\t[a-z]/' "$1" \
        | sed -E 's/\.L[0-9]+/.L/g'
}
for o in O2 O3; do
    $CXX $FLAGS -$o -DNDEBUG -S -o build/codegen-$o-release.s $SRC
    check "-$o release: with_ranked == with_std" \
        '[ -n "$(body build/codegen-$o-release.s _Z8with_stdRSt5mutexRi)" ] && \
         [ "$(body build/codegen-$o-release.s _Z8with_stdRSt5mutexRi)" = \
           "$(body build/codegen-$o-release.s _Z11with_rankedRN10sync_bench12ranked_mutexERi)" ]'
done
$CXX $FLAGS -O3 -S -o build/codegen-O3-checked.s $SRC
check "-O3 checked: no thread_local init guard" '! grep -q "_ZGV" build/codegen-O3-checked.s'

[ "$fails" = 0 ] && echo "CODEGEN OK" || { echo "$fails FAILED"; exit 1; }
