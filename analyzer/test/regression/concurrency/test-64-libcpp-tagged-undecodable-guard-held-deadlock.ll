; Regression test for the deadlock check on an object that is held through a
; guard whose symbol cannot be decoded (libc++ ABI-tagged names). Each function
; is an entry point. Deadlocks, which must be errors:
; - _Z9twoGuardsPv: two std::__1::lock_guard on @m;
; - _Z9guardLockPv: a std::__1::lock_guard on @m, then @m.lock();
; - _Z6relockPv: a std::__1::unique_lock on @m, then lock() on the guard;
; - _Z8deferredPv: @m.lock(), a deferred std::__1::unique_lock on @m, then
;   lock() on the guard.
; No deadlock, which must be ok:
; - _Z6unlockPv: a std::__1::unique_lock on @m, unlock() and lock() on the
;   guard, its destructor, then @m.lock() and @m.unlock();
; - _Z6scopesPv: a std::__1::lock_guard on @m, its destructor, then a second
;   one;
; - _Z6throwsPv: the constructor of a std::__1::lock_guard on @m throws, and
;   the landing pad locks @m (the guard never held it).
; The guards' template argument is the undefined substitution S9_, so their
; symbols are deliberately not demanglable. They stand for any symbol the host
; demangler cannot decode. It is unknown what such a guard wraps, so what it
; holds never protects a memory access, but it is held: locking it again is a
; deadlock.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@m = global [40 x i8] zeroinitializer, align 8

declare void @_ZNSt3__15mutex4lockEv(ptr)
declare void @_ZNSt3__15mutex6unlockEv(ptr)
declare void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_(ptr, ptr)
declare void @_ZNSt3__110lock_guardIS9_ED2B8ne200100Ev(ptr)
declare void @_ZNSt3__111unique_lockIS9_EC2B8ne200100ERS9_(ptr, ptr)
declare void @_ZNSt3__111unique_lockIS9_EC2B8ne200100ERS9_NS_12defer_lock_tE(ptr, ptr)
declare void @_ZNSt3__111unique_lockIS9_E4lockB8ne200100Ev(ptr)
declare void @_ZNSt3__111unique_lockIS9_E6unlockB8ne200100Ev(ptr)
declare void @_ZNSt3__111unique_lockIS9_ED2B8ne200100Ev(ptr)
declare i32 @__gxx_personality_v0(...)

define ptr @_Z9twoGuardsPv(ptr %arg) {
  %g = alloca [8 x i8], align 8
  %g2 = alloca [8 x i8], align 8
  call void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_(ptr %g, ptr @m)
  call void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_(ptr %g2, ptr @m)
  ret ptr null
}

define ptr @_Z9guardLockPv(ptr %arg) {
  %g = alloca [8 x i8], align 8
  call void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_(ptr %g, ptr @m)
  call void @_ZNSt3__15mutex4lockEv(ptr @m)
  ret ptr null
}

define ptr @_Z6relockPv(ptr %arg) {
  %g = alloca [16 x i8], align 8
  call void @_ZNSt3__111unique_lockIS9_EC2B8ne200100ERS9_(ptr %g, ptr @m)
  call void @_ZNSt3__111unique_lockIS9_E4lockB8ne200100Ev(ptr %g)
  ret ptr null
}

define ptr @_Z8deferredPv(ptr %arg) {
  %g = alloca [16 x i8], align 8
  call void @_ZNSt3__15mutex4lockEv(ptr @m)
  call void @_ZNSt3__111unique_lockIS9_EC2B8ne200100ERS9_NS_12defer_lock_tE(ptr %g, ptr @m)
  call void @_ZNSt3__111unique_lockIS9_E4lockB8ne200100Ev(ptr %g)
  ret ptr null
}

define ptr @_Z6unlockPv(ptr %arg) {
  %g = alloca [16 x i8], align 8
  call void @_ZNSt3__111unique_lockIS9_EC2B8ne200100ERS9_(ptr %g, ptr @m)
  call void @_ZNSt3__111unique_lockIS9_E6unlockB8ne200100Ev(ptr %g)
  call void @_ZNSt3__111unique_lockIS9_E4lockB8ne200100Ev(ptr %g)
  call void @_ZNSt3__111unique_lockIS9_ED2B8ne200100Ev(ptr %g)
  call void @_ZNSt3__15mutex4lockEv(ptr @m)
  call void @_ZNSt3__15mutex6unlockEv(ptr @m)
  ret ptr null
}

define ptr @_Z6scopesPv(ptr %arg) {
  %g = alloca [8 x i8], align 8
  %g2 = alloca [8 x i8], align 8
  call void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_(ptr %g, ptr @m)
  call void @_ZNSt3__110lock_guardIS9_ED2B8ne200100Ev(ptr %g)
  call void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_(ptr %g2, ptr @m)
  call void @_ZNSt3__110lock_guardIS9_ED2B8ne200100Ev(ptr %g2)
  ret ptr null
}

define ptr @_Z6throwsPv(ptr %arg) personality ptr @__gxx_personality_v0 {
  %g = alloca [8 x i8], align 8
  invoke void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_(ptr %g, ptr @m)
          to label %cont unwind label %lpad

cont:
  call void @_ZNSt3__110lock_guardIS9_ED2B8ne200100Ev(ptr %g)
  ret ptr null

lpad:
  %lp = landingpad { ptr, i32 }
          cleanup
  call void @_ZNSt3__15mutex4lockEv(ptr @m)
  call void @_ZNSt3__15mutex6unlockEv(ptr @m)
  ret ptr null
}

define i32 @main() {
  ret i32 0
}
