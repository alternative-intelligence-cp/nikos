; Regression test for a write under a reader guard in main, with the thread
; created by a helper function (libc++ ABI-tagged names):
; - worker writes @counter under an exclusive std::__1::unique_lock on @sm;
; - main calls _Z5spawnv (which calls pthread_create) and writes @counter
;   under a std::__1::lock_guard wrapping a deferred std::__1::shared_lock.
; The reader guard holds only a reader lock: it must not protect the write, and
; it must count as a use of mutexes (the number of threads known to be running
; in main is 0). The write in main must warn; the write in worker is protected.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@sm = global [168 x i8] zeroinitializer, align 8
@config = global i32 0, align 4
@counter = global i32 0, align 4

declare void @_ZNSt3__111unique_lockINS_12shared_mutexEEC2B8ne200100ERS1_(ptr, ptr)
declare void @_ZNSt3__111unique_lockINS_12shared_mutexEED2B8ne200100Ev(ptr)
declare void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr, ptr)
declare void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr)
declare void @_ZNSt3__110lock_guardINS_11shared_lockINS_12shared_mutexEEEEC2B8ne200100ERS3_(ptr, ptr)
declare void @_ZNSt3__110lock_guardINS_11shared_lockINS_12shared_mutexEEEED2B8ne200100Ev(ptr)
declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i32 @pthread_join(i64, ptr)

define ptr @_Z6workerPv(ptr %arg) {
  %w = alloca [16 x i8], align 8
  call void @_ZNSt3__111unique_lockINS_12shared_mutexEEC2B8ne200100ERS1_(ptr %w, ptr @sm)
  %v = load i32, ptr @counter, align 4
  %inc = add nsw i32 %v, 1
  store i32 %inc, ptr @counter, align 4
  call void @_ZNSt3__111unique_lockINS_12shared_mutexEED2B8ne200100Ev(ptr %w)
  ret ptr null
}

define i64 @_Z5spawnv() noinline {
  %t = alloca i64, align 8
  %rc = call i32 @pthread_create(ptr %t, ptr null, ptr @_Z6workerPv, ptr null)
  %h = load i64, ptr %t, align 8
  ret i64 %h
}

define i32 @main() {
  %r = alloca [16 x i8], align 8
  %g = alloca [8 x i8], align 8
  %h = call i64 @_Z5spawnv()
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr %r, ptr @sm)
  call void @_ZNSt3__110lock_guardINS_11shared_lockINS_12shared_mutexEEEEC2B8ne200100ERS3_(ptr %g, ptr %r)
  %v = load i32, ptr @counter, align 4
  %inc = add nsw i32 %v, 1
  store i32 %inc, ptr @counter, align 4
  call void @_ZNSt3__110lock_guardINS_11shared_lockINS_12shared_mutexEEEED2B8ne200100Ev(ptr %g)
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr %r)
  %jr = call i32 @pthread_join(i64 %h, ptr null)
  ret i32 0
}
