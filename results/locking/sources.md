# Pinned sources for the locking post (checked 2026-11-19)

## HotSpot (OpenJDK, tag jdk-27-ga)

- Rank check: `Mutex::check_rank`, mutex.cpp lines 421-474
  https://github.com/openjdk/jdk/blob/jdk-27-ga/src/hotspot/share/runtime/mutex.cpp#L421-L474
  Rule (comment at the violation branch): "if m1 is the lowest ranked mutex that the thread
  holds and m2 is the mutex the thread is trying to acquire, then deadlock prevention rules
  require that the rank of m2 be less than the rank of m1." Same convention as
  `ranked_mutex` (strictly lower; equal is a violation: `least->rank() <= this->rank()`).
- Debug only: `void check_rank(Thread* thread) NOT_DEBUG_RETURN;` (mutex.hpp line 146), and the
  definition sits inside `#ifdef ASSERT` (mutex.cpp lines 386-547). Product builds compile it out,
  as `ranked_mutex` does with `NDEBUG`.
  https://github.com/openjdk/jdk/blob/jdk-27-ga/src/hotspot/share/runtime/mutex.hpp#L146
- **`try_lock` DOES check rank in HotSpot** (mutex.cpp lines 160-191): `try_lock()` calls
  `try_lock_inner(true /* do_rank_checks */)`; the opt-out is a separate
  `try_lock_without_rank_check()`, which marks the lock `_skip_rank_check`.
  https://github.com/openjdk/jdk/blob/jdk-27-ga/src/hotspot/share/runtime/mutex.cpp#L160-L191
  => `ranked_mutex::try_lock` skipping the check is a deliberate DIFFERENCE from HotSpot, not
  parity. The post must say so.
- Rank assignments: `mutex_init()`, mutexLocker.cpp line 202 onward, e.g.
  `MUTEX_DEFN(tty_lock, PaddedMutex, tty);` (line 203), with `MUTEX_DEFL` deriving a rank one
  below a named held lock (line 196).
  https://github.com/openjdk/jdk/blob/jdk-27-ga/src/hotspot/share/runtime/mutexLocker.cpp#L192-L203

## Linux lockdep (tag v6.12)

https://github.com/torvalds/linux/blob/v6.12/Documentation/locking/lockdep-design.rst
- Works on lock *classes* (lines 8-30), not instances, and records every order that "ever
  happened" over the kernel's lifetime; reports a cycle in that dependency graph.
- Lines 281-293: proves deadlock-freedom for every single-task locking sequence that occurred
  at least once; multi-task scenarios do not have to happen concurrently.
- One sentence for the post: lockdep needs no ranks declared up front, but like TSan it needs
  both halves of a cycle to have run at some point (in any order, at any time, across the
  whole uptime); a rank check needs only the bad half plus the declared rank.

## absl::Mutex deadlock detection (abseil tag 20260107.1)

https://github.com/abseil/abseil-cpp/blob/20260107.1/absl/synchronization/mutex.h#L1293-L1307
- `SetMutexDeadlockDetectionMode(OnDeadlockCycle::{kIgnore,kReport,kAbort})`: in debug builds
  maintains a lock-ordering ("acquired-before") graph and reports or aborts when a cycle is
  detected. `Mutex::ForgetDeadlockInfo()` (line 495) resets a mutex's history.
- One sentence: same family as TSan and lockdep (graph of observed orders, cycle needs both
  halves), but in-process and without a sanitizer build; only for `absl::Mutex`.

## Clang thread safety analysis (Clang 20.1.0 docs)

https://releases.llvm.org/20.1.0/tools/clang/docs/ThreadSafetyAnalysis.html#acquired-before-acquired-after
- `ACQUIRED_BEFORE(...)` / `ACQUIRED_AFTER(...)` on mutex member declarations declare an
  acquisition order checked at compile time.
- Caveat, verbatim from the same page: "ACQUIRED_BEFORE(…) and ACQUIRED_AFTER(…) support is
  still experimental." and "are currently being developed under the -Wthread-safety-beta
  flag." Requires annotated (CAPABILITY) mutex wrappers.
- One sentence: catches the inversion before the program ever runs, where it can see both
  acquisitions in the analysed code, but is experimental and limited to annotated members.
