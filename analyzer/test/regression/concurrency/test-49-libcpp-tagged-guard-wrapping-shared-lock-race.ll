; Regression test for libc++ ABI-tagged std::scoped_lock and std::lock_guard
; wrapping std::shared_lock<std::shared_mutex>:
; - worker wraps two deferred shared_lock readers in a variadic
;   std::__1::scoped_lock (whose second template argument uses an Itanium
;   substitution S3_) and writes @counter;
; - main wraps a deferred shared_lock reader in std::__1::lock_guard and
;   writes @counter.
; Neither reader lock may enter the exclusive lockset; both writes must warn.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@sm1 = global [144 x i8] zeroinitializer, align 8
@sm2 = global [144 x i8] zeroinitializer, align 8
@counter = global i32 0, align 4

declare void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr, ptr)
declare void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr)
declare void @_ZNSt3__111scoped_lockIJNS_11shared_lockINS_12shared_mutexEEES3_EEC2B8ne200100ERS3_S5_(ptr, ptr, ptr)
declare void @_ZNSt3__111scoped_lockIJNS_11shared_lockINS_12shared_mutexEEES3_EED2B8ne200100Ev(ptr)
declare void @_ZNSt3__110lock_guardINS_11shared_lockINS_12shared_mutexEEEEC2B8ne200100ERS3_(ptr, ptr)
declare void @_ZNSt3__110lock_guardINS_11shared_lockINS_12shared_mutexEEEED2B8ne200100Ev(ptr)
declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i32 @pthread_join(i64, ptr)

define ptr @_Z6workerPv(ptr %arg) {
  %r1 = alloca [16 x i8], align 8
  %r2 = alloca [16 x i8], align 8
  %g = alloca [16 x i8], align 8
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr %r1, ptr @sm1)
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr %r2, ptr @sm2)
  call void @_ZNSt3__111scoped_lockIJNS_11shared_lockINS_12shared_mutexEEES3_EEC2B8ne200100ERS3_S5_(ptr %g, ptr %r1, ptr %r2)
  %v = load i32, ptr @counter, align 4
  %inc = add nsw i32 %v, 1
  store i32 %inc, ptr @counter, align 4
  call void @_ZNSt3__111scoped_lockIJNS_11shared_lockINS_12shared_mutexEEES3_EED2B8ne200100Ev(ptr %g)
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr %r2)
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr %r1)
  ret ptr null
}

define i32 @main() {
  %t = alloca i64, align 8
  %r = alloca [16 x i8], align 8
  %g = alloca [8 x i8], align 8
  %rc = call i32 @pthread_create(ptr %t, ptr null, ptr @_Z6workerPv, ptr null)
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr %r, ptr @sm1)
  call void @_ZNSt3__110lock_guardINS_11shared_lockINS_12shared_mutexEEEEC2B8ne200100ERS3_(ptr %g, ptr %r)
  %v = load i32, ptr @counter, align 4
  %inc = add nsw i32 %v, 1
  store i32 %inc, ptr @counter, align 4
  call void @_ZNSt3__110lock_guardINS_11shared_lockINS_12shared_mutexEEEED2B8ne200100Ev(ptr %g)
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr %r)
  %h = load i64, ptr %t, align 8
  %jr = call i32 @pthread_join(i64 %h, ptr null)
  ret i32 0
}
