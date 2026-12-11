; Regression test for libc++ ABI-tagged unique_lock::release() and
; shared_mutex::unlock(), plus recursive_mutex re-locking without false
; self-deadlock error:
; - worker acquires @smtx via unique_lock<shared_mutex>, calls release(),
;   unlocks @smtx via ABI-tagged shared_mutex::unlock(), and writes @shared
;   with no lock held (must warn -> unsafe);
; - main locks @rmtx twice recursively (must not report a deadlock error).
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@smtx = global [144 x i8] zeroinitializer, align 8
@rmtx = global [40 x i8] zeroinitializer, align 8
@shared = global i32 0, align 4

declare void @_ZNSt3__111unique_lockINS_12shared_mutexEEC2B8ne200100ERS1_(ptr, ptr)
declare ptr @_ZNSt3__111unique_lockINS_12shared_mutexEE7releaseB8ne200100Ev(ptr)
declare void @_ZNSt3__111unique_lockINS_12shared_mutexEED2B8ne200100Ev(ptr)
declare void @_ZNSt3__112shared_mutex6unlockB8ne200100Ev(ptr)
declare void @_ZNSt3__115recursive_mutex4lockEv(ptr)
declare void @_ZNSt3__115recursive_mutex6unlockEv(ptr)

define ptr @_Z6workerPv(ptr %arg) {
  %lk = alloca [16 x i8], align 8
  call void @_ZNSt3__111unique_lockINS_12shared_mutexEEC2B8ne200100ERS1_(ptr %lk, ptr @smtx)
  %raw = call ptr @_ZNSt3__111unique_lockINS_12shared_mutexEE7releaseB8ne200100Ev(ptr %lk)
  call void @_ZNSt3__112shared_mutex6unlockB8ne200100Ev(ptr @smtx)
  store i32 1, ptr @shared, align 4
  call void @_ZNSt3__111unique_lockINS_12shared_mutexEED2B8ne200100Ev(ptr %lk)
  ret ptr null
}

declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i32 @pthread_join(i64, ptr)

define i32 @main() {
  %t = alloca i64, align 8
  %r = call i32 @pthread_create(ptr %t, ptr null, ptr @_Z6workerPv, ptr null)
  call void @_ZNSt3__115recursive_mutex4lockEv(ptr @rmtx)
  call void @_ZNSt3__115recursive_mutex4lockEv(ptr @rmtx)
  call void @_ZNSt3__115recursive_mutex6unlockEv(ptr @rmtx)
  call void @_ZNSt3__115recursive_mutex6unlockEv(ptr @rmtx)
  %h = load i64, ptr %t, align 8
  %j = call i32 @pthread_join(i64 %h, ptr null)
  ret i32 0
}
