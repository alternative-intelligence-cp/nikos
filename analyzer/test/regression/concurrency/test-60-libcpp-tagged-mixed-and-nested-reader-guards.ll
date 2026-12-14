; Regression test for guards over std::__1::shared_lock and
; std::__1::shared_mutex (libc++ ABI-tagged names). Each thread routine writes
; @counter under one kind of guard:
; - _Z6mixed1Pv: std::__1::scoped_lock<mutex, shared_lock<shared_mutex>>.
;   The std::mutex is locked exclusively: the write is protected.
; - _Z6mixed2Pv: std::__1::scoped_lock<shared_lock<shared_mutex>, mutex>.
;   The same in the other order: the write is protected.
; - _Z6nestedPv: std::__1::unique_lock<shared_lock<shared_mutex>>, deferred,
;   then lock(). It holds only a reader lock: the write must warn.
; - _Z7controlPv: std::__1::lock_guard<shared_mutex>, then
;   std::__1::unique_lock<shared_mutex>. Both lock the std::shared_mutex
;   exclusively: the writes are protected.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@sm = global [168 x i8] zeroinitializer, align 8
@m = global [40 x i8] zeroinitializer, align 8
@counter = global i32 0, align 4

declare void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr, ptr)
declare void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr)
declare void @_ZNSt3__111scoped_lockIJNS_5mutexENS_11shared_lockINS_12shared_mutexEEEEEC2B8ne200100ERS1_RS4_(ptr, ptr, ptr)
declare void @_ZNSt3__111scoped_lockIJNS_5mutexENS_11shared_lockINS_12shared_mutexEEEEED2B8ne200100Ev(ptr)
declare void @_ZNSt3__111scoped_lockIJNS_11shared_lockINS_12shared_mutexEEENS_5mutexEEEC2B8ne200100ERS3_RS4_(ptr, ptr, ptr)
declare void @_ZNSt3__111scoped_lockIJNS_11shared_lockINS_12shared_mutexEEENS_5mutexEEED2B8ne200100Ev(ptr)
declare void @_ZNSt3__111unique_lockINS_11shared_lockINS_12shared_mutexEEEEC2B8ne200100ERS3_NS_12defer_lock_tE(ptr, ptr)
declare void @_ZNSt3__111unique_lockINS_11shared_lockINS_12shared_mutexEEEE4lockB8ne200100Ev(ptr)
declare void @_ZNSt3__111unique_lockINS_11shared_lockINS_12shared_mutexEEEED2B8ne200100Ev(ptr)
declare void @_ZNSt3__110lock_guardINS_12shared_mutexEEC2B8ne200100ERS1_(ptr, ptr)
declare void @_ZNSt3__110lock_guardINS_12shared_mutexEED2B8ne200100Ev(ptr)
declare void @_ZNSt3__111unique_lockINS_12shared_mutexEEC2B8ne200100ERS1_(ptr, ptr)
declare void @_ZNSt3__111unique_lockINS_12shared_mutexEED2B8ne200100Ev(ptr)
declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i32 @pthread_join(i64, ptr)

define ptr @_Z6mixed1Pv(ptr %arg) {
  %r = alloca [16 x i8], align 8
  %g = alloca [16 x i8], align 8
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr %r, ptr @sm)
  call void @_ZNSt3__111scoped_lockIJNS_5mutexENS_11shared_lockINS_12shared_mutexEEEEEC2B8ne200100ERS1_RS4_(ptr %g, ptr @m, ptr %r)
  %v = load i32, ptr @counter, align 4
  %inc = add nsw i32 %v, 1
  store i32 %inc, ptr @counter, align 4
  call void @_ZNSt3__111scoped_lockIJNS_5mutexENS_11shared_lockINS_12shared_mutexEEEEED2B8ne200100Ev(ptr %g)
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr %r)
  ret ptr null
}

define ptr @_Z6mixed2Pv(ptr %arg) {
  %r = alloca [16 x i8], align 8
  %g = alloca [16 x i8], align 8
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr %r, ptr @sm)
  call void @_ZNSt3__111scoped_lockIJNS_11shared_lockINS_12shared_mutexEEENS_5mutexEEEC2B8ne200100ERS3_RS4_(ptr %g, ptr %r, ptr @m)
  %v = load i32, ptr @counter, align 4
  %inc = add nsw i32 %v, 1
  store i32 %inc, ptr @counter, align 4
  call void @_ZNSt3__111scoped_lockIJNS_11shared_lockINS_12shared_mutexEEENS_5mutexEEED2B8ne200100Ev(ptr %g)
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr %r)
  ret ptr null
}

define ptr @_Z6nestedPv(ptr %arg) {
  %r = alloca [16 x i8], align 8
  %g = alloca [16 x i8], align 8
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr %r, ptr @sm)
  call void @_ZNSt3__111unique_lockINS_11shared_lockINS_12shared_mutexEEEEC2B8ne200100ERS3_NS_12defer_lock_tE(ptr %g, ptr %r)
  call void @_ZNSt3__111unique_lockINS_11shared_lockINS_12shared_mutexEEEE4lockB8ne200100Ev(ptr %g)
  %v = load i32, ptr @counter, align 4
  %inc = add nsw i32 %v, 1
  store i32 %inc, ptr @counter, align 4
  call void @_ZNSt3__111unique_lockINS_11shared_lockINS_12shared_mutexEEEED2B8ne200100Ev(ptr %g)
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr %r)
  ret ptr null
}

define ptr @_Z7controlPv(ptr %arg) {
  %g1 = alloca [8 x i8], align 8
  %g2 = alloca [16 x i8], align 8
  call void @_ZNSt3__110lock_guardINS_12shared_mutexEEC2B8ne200100ERS1_(ptr %g1, ptr @sm)
  %v = load i32, ptr @counter, align 4
  %inc = add nsw i32 %v, 1
  store i32 %inc, ptr @counter, align 4
  call void @_ZNSt3__110lock_guardINS_12shared_mutexEED2B8ne200100Ev(ptr %g1)
  call void @_ZNSt3__111unique_lockINS_12shared_mutexEEC2B8ne200100ERS1_(ptr %g2, ptr @sm)
  %v2 = load i32, ptr @counter, align 4
  %inc2 = add nsw i32 %v2, 1
  store i32 %inc2, ptr @counter, align 4
  call void @_ZNSt3__111unique_lockINS_12shared_mutexEED2B8ne200100Ev(ptr %g2)
  ret ptr null
}

define i32 @main() {
  %t1 = alloca i64, align 8
  %t2 = alloca i64, align 8
  %t3 = alloca i64, align 8
  %t4 = alloca i64, align 8
  %rc1 = call i32 @pthread_create(ptr %t1, ptr null, ptr @_Z6mixed1Pv, ptr null)
  %rc2 = call i32 @pthread_create(ptr %t2, ptr null, ptr @_Z6mixed2Pv, ptr null)
  %rc3 = call i32 @pthread_create(ptr %t3, ptr null, ptr @_Z6nestedPv, ptr null)
  %rc4 = call i32 @pthread_create(ptr %t4, ptr null, ptr @_Z7controlPv, ptr null)
  %h1 = load i64, ptr %t1, align 8
  %j1 = call i32 @pthread_join(i64 %h1, ptr null)
  %h2 = load i64, ptr %t2, align 8
  %j2 = call i32 @pthread_join(i64 %h2, ptr null)
  %h3 = load i64, ptr %t3, align 8
  %j3 = call i32 @pthread_join(i64 %h3, ptr null)
  %h4 = load i64, ptr %t4, align 8
  %j4 = call i32 @pthread_join(i64 %h4, ptr null)
  ret i32 0
}
