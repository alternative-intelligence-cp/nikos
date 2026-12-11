; Regression test for libc++ ABI-tagged std::unique_lock::swap and std::swap:
; guard %a acquires @mtx, %a.swap(%b) moves ownership to %b, std::swap(%b, %c)
; moves ownership to %c, and %c.unlock() releases @mtx so the write to @shared
; holds no lock. If either swap mangling is unrecognised, @mtx stays held and
; the race is missed.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@mtx = global [40 x i8] zeroinitializer, align 8
@shared = global i32 0, align 4

declare void @_ZNSt3__111unique_lockINS_5mutexEEC2B8ne200100ERS1_(ptr, ptr)
declare void @_ZNSt3__111unique_lockINS_5mutexEEC2B8ne200100Ev(ptr)
declare void @_ZNSt3__111unique_lockINS_5mutexEE4swapB8ne200100ERS2_(ptr, ptr)
declare void @_ZNSt3__14swapB8ne200100INS_5mutexEEEvRNS_11unique_lockIT_EES5_(ptr, ptr)
declare void @_ZNSt3__111unique_lockINS_5mutexEE6unlockB8ne200100Ev(ptr)
declare void @_ZNSt3__111unique_lockINS_5mutexEED2B8ne200100Ev(ptr)

define ptr @_Z6workerPv(ptr %arg) {
  %a = alloca [16 x i8], align 8
  %b = alloca [16 x i8], align 8
  %c = alloca [16 x i8], align 8
  call void @_ZNSt3__111unique_lockINS_5mutexEEC2B8ne200100ERS1_(ptr %a, ptr @mtx)
  call void @_ZNSt3__111unique_lockINS_5mutexEEC2B8ne200100Ev(ptr %b)
  call void @_ZNSt3__111unique_lockINS_5mutexEEC2B8ne200100Ev(ptr %c)
  call void @_ZNSt3__111unique_lockINS_5mutexEE4swapB8ne200100ERS2_(ptr %a, ptr %b)
  call void @_ZNSt3__14swapB8ne200100INS_5mutexEEEvRNS_11unique_lockIT_EES5_(ptr %b, ptr %c)
  call void @_ZNSt3__111unique_lockINS_5mutexEE6unlockB8ne200100Ev(ptr %c)
  store i32 1, ptr @shared, align 4
  call void @_ZNSt3__111unique_lockINS_5mutexEED2B8ne200100Ev(ptr %c)
  call void @_ZNSt3__111unique_lockINS_5mutexEED2B8ne200100Ev(ptr %b)
  call void @_ZNSt3__111unique_lockINS_5mutexEED2B8ne200100Ev(ptr %a)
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
