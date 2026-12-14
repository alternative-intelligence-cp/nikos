; Regression test for a reader guard constructed at a location where an
; exclusive guard was constructed before (libc++ ABI-tagged names):
; - main constructs a std::__1::lock_guard<mutex> on @m at %g and never
;   destroys it, so @m stays held;
; - it then constructs a std::__1::lock_guard wrapping a deferred
;   std::__1::shared_lock at the same %g, destroys that guard, and writes
;   @counter.
; The constructor of the reader guard binds its location to no mutex: the
; binding the first guard left there (%g to @m) must be erased, as the
; constructors of the other guards do. With the old binding left in place, the
; reader guard's destructor released @m and the write was reported as
; unprotected, although @m is still held.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@sm = global [168 x i8] zeroinitializer, align 8
@m = global [40 x i8] zeroinitializer, align 8
@counter = global i32 0, align 4

declare void @_ZNSt3__110lock_guardINS_5mutexEEC2B8ne200100ERS1_(ptr, ptr)
declare void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr, ptr)
declare void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr)
declare void @_ZNSt3__110lock_guardINS_11shared_lockINS_12shared_mutexEEEEC2B8ne200100ERS3_(ptr, ptr)
declare void @_ZNSt3__110lock_guardINS_11shared_lockINS_12shared_mutexEEEED2B8ne200100Ev(ptr)

define i32 @main() {
  %r = alloca [16 x i8], align 8
  %g = alloca [8 x i8], align 8
  call void @_ZNSt3__110lock_guardINS_5mutexEEC2B8ne200100ERS1_(ptr %g, ptr @m)
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr %r, ptr @sm)
  call void @_ZNSt3__110lock_guardINS_11shared_lockINS_12shared_mutexEEEEC2B8ne200100ERS3_(ptr %g, ptr %r)
  call void @_ZNSt3__110lock_guardINS_11shared_lockINS_12shared_mutexEEEED2B8ne200100Ev(ptr %g)
  store i32 1, ptr @counter, align 4
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr %r)
  ret i32 0
}
