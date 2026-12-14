; Regression test for the deadlock check on a guard whose symbol cannot be
; decoded (libc++ ABI-tagged names):
; - main locks @m with std::__1::mutex::lock(), then constructs a
;   std::__1::lock_guard on @m: a self-deadlock, which must be an error;
; - _Z5adoptPv locks @m the same way, then hands it to a std::__1::lock_guard
;   constructed with std::adopt_lock: the guard takes over the lock that is
;   held, it does not lock again, and no deadlock must be reported. The write
;   under it is reported: a mutex adopted by such a guard leaves the exclusive
;   lockset at once (see test-65).
; The guards' template argument is the undefined substitution S9_, so their
; symbols are deliberately not demanglable. They stand for any symbol the host
; demangler cannot decode. Such a guard adds no mutex to the lockset, since it
; is unknown what it wraps, but a constructor that locks an object which is
; already held deadlocks whatever the object is.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@m = global [40 x i8] zeroinitializer, align 8
@counter = global i32 0, align 4

declare void @_ZNSt3__15mutex4lockEv(ptr)
declare void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_(ptr, ptr)
declare void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_NS_12adopt_lock_tE(ptr, ptr)
declare void @_ZNSt3__110lock_guardIS9_ED2B8ne200100Ev(ptr)

define ptr @_Z5adoptPv(ptr %arg) {
  %g = alloca [8 x i8], align 8
  call void @_ZNSt3__15mutex4lockEv(ptr @m)
  call void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_NS_12adopt_lock_tE(ptr %g, ptr @m)
  store i32 1, ptr @counter, align 4
  call void @_ZNSt3__110lock_guardIS9_ED2B8ne200100Ev(ptr %g)
  ret ptr null
}

define i32 @main() {
  %g = alloca [8 x i8], align 8
  call void @_ZNSt3__15mutex4lockEv(ptr @m)
  call void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_(ptr %g, ptr @m)
  store i32 2, ptr @counter, align 4
  call void @_ZNSt3__110lock_guardIS9_ED2B8ne200100Ev(ptr %g)
  ret i32 0
}
