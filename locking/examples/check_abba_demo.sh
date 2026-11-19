#!/usr/bin/env bash
# check_abba_demo.sh -- asserts what the ABBA demo is there to show (make demo-locking):
#   ThreadSanitizer reports the lock-order inversion only when both orders run in one
#   process; ranked_mutex aborts on the bad order alone, the first time it runs.
# Outputs are kept in build/abba-<build>-<mode>.txt for the blog post.
set -u
cd "$(dirname "$0")/../.."
fails=0
check() { if eval "$2"; then echo "  ok   $1"; else echo "  FAIL $1"; fails=$((fails + 1)); fi; }
run() { ./build/abba_"$1" "$2" > build/abba-"$1"-"$2".txt 2>&1; echo $?; }
MSG='acquiring "A" (rank 20) while holding "B" (rank 10)'

rc=$(run tsan good)
check "tsan good: exit 0, no report" '[ "$rc" = 0 ] && ! grep -q lock-order-inversion build/abba-tsan-good.txt'
rc=$(run tsan bad)
check "tsan bad: exit 0, no report" '[ "$rc" = 0 ] && ! grep -q lock-order-inversion build/abba-tsan-bad.txt'
rc=$(run tsan both)
check "tsan both: lock-order-inversion reported" 'grep -q "lock-order-inversion" build/abba-tsan-both.txt'
rc=$(run ranked good)
check "ranked good: exit 0" '[ "$rc" = 0 ]'
rc=$(run ranked bad)
check "ranked bad: SIGABRT with both lock names" '[ "$rc" = 134 ] && grep -qF "$MSG" build/abba-ranked-bad.txt'
rc=$(run ranked both)
check "ranked both: SIGABRT with both lock names" '[ "$rc" = 134 ] && grep -qF "$MSG" build/abba-ranked-both.txt'

[ "$fails" = 0 ] && echo "DEMO OK" || { echo "$fails FAILED"; exit 1; }
