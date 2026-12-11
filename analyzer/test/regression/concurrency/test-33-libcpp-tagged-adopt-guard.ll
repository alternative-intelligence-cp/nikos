; Regression test for libc++ ABI-tagged lock guard manglings. libc++ 20 marks
; the lock guards' members _LIBCPP_HIDE_FROM_ABI, which adds an ABI tag
; ("B8ne200100") after the constructor or destructor name. m.lock() takes the
; mutex, a lock_guard adopts it, and the guard's destructor releases it: the
; second write to @shared holds no lock. Without the tag, the destructor was
; not recognised, @mtx stayed in the lockset and the race was not reported.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@mtx = global [40 x i8] zeroinitializer, align 8
@shared = global i32 0, align 4

declare void @_ZNSt3__15mutex4lockEv(ptr)
declare void @_ZNSt3__110lock_guardINS_5mutexEEC2B8ne200100ERS1_NS_12adopt_lock_tE(ptr, ptr)
declare void @_ZNSt3__110lock_guardINS_5mutexEED2B8ne200100Ev(ptr)

define ptr @_Z6workerPv(ptr %arg) {
  %g = alloca [8 x i8], align 8
  call void @_ZNSt3__15mutex4lockEv(ptr @mtx)
  call void @_ZNSt3__110lock_guardINS_5mutexEEC2B8ne200100ERS1_NS_12adopt_lock_tE(ptr %g, ptr @mtx)
  store i32 1, ptr @shared, align 4
  call void @_ZNSt3__110lock_guardINS_5mutexEED2B8ne200100Ev(ptr %g)
  store i32 2, ptr @shared, align 4
  ret ptr null
}

declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i32 @pthread_join(i64, ptr)

define i32 @main() {
  %t = alloca i64, align 8
  %r = call i32 @pthread_create(ptr %t, ptr null, ptr @_Z6workerPv, ptr null)
  %h = load i64, ptr %t, align 8
  %j = call i32 @pthread_join(i64 %h, ptr null)
  ret i32 0
}
