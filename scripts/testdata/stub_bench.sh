#!/usr/bin/env bash
# Stand-in for build/bench_queue in test_run_part3.sh: prints the CSV header and one OK
# row per selected variant for the requested mix. STUB_MODE changes the ending:
#   ok (default) | sleep (hang 30 s) | sigkill (kill -9 itself after the header) |
#   abort (exit 134 after the header, like an uncaught bad_alloc)
payload=int64 n=8 mix="" variant=""
while [ $# -gt 0 ]; do case $1 in
  --payload) payload=$2; shift 2 ;; --n) n=$2; shift 2 ;; --mix) mix=$2; shift 2 ;;
  --variant) variant=$2; shift 2 ;; *) shift 2 ;; esac; done
echo "variant,payload,n,push,producers,consumers,median_ns,min_ns,max_ns,status"
case ${STUB_MODE:-ok} in
  sleep) sleep 30 ;; sigkill) kill -9 $$ ;; abort) exit 134 ;;
esac
push=copy; [ "$payload" = string-move ] && push=move
for v in ${variant:-MutexQueue MutexLinkedQueue TwoLockQueue TwoLockQueueDeferred LockFreeRing1024}; do
  echo "$v,${payload%-move},$n,$push,${mix%x*},${mix#*x},100.00,90.00,110.00,OK"
done
