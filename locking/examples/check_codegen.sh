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

# 3. with NDEBUG, a wait through ranked_condition_variable makes the same calls as one through
#    std::condition_variable and adds no atomic instruction; a checked build calls the rank
#    diagnostic as well (so the comparison can fail)
WAIT_SRC=locking/examples/codegen_probe_wait.cpp
NATIVE=_Z11wait_nativeRSt18condition_variableRSt11unique_lockISt5mutexERb
RANKED=_Z11wait_rankedRN10sync_bench25ranked_condition_variableERSt11unique_lockINS_12ranked_mutexEERb
calls() { body "$1" "$2" | awk '$1 == "call" || ($1 == "jmp" && $2 ~ /^_/) { print $2 }' | sort -u; }
for o in O2 O3; do
    $CXX $FLAGS -$o -DNDEBUG -S -o build/codegen-wait-$o-release.s $WAIT_SRC || fails=$((fails + 1))
    check "-$o release: wait_ranked calls what wait_native calls" \
        '[ -n "$(calls build/codegen-wait-$o-release.s $NATIVE)" ] && \
         [ "$(calls build/codegen-wait-$o-release.s $NATIVE)" = \
           "$(calls build/codegen-wait-$o-release.s $RANKED)" ]'
    check "-$o release: wait_ranked has no atomic instruction" \
        'body build/codegen-wait-$o-release.s $RANKED | \
         awk "{ n++ } \$1 == \"lock\" || \$1 ~ /^xchg/ { bad++ } END { exit !(n > 0 && !bad) }"'
done
$CXX $FLAGS -O3 -S -o build/codegen-wait-O3-checked.s $WAIT_SRC || fails=$((fails + 1))
check "-O3 checked: wait_ranked calls more than wait_native" \
    '[ -n "$(calls build/codegen-wait-O3-checked.s $RANKED)" ] && \
     [ "$(calls build/codegen-wait-O3-checked.s $NATIVE)" != \
       "$(calls build/codegen-wait-O3-checked.s $RANKED)" ]'

[ "$fails" = 0 ] && echo "CODEGEN OK" || { echo "$fails FAILED"; exit 1; }
