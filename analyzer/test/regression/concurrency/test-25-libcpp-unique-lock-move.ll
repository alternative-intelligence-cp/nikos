; Regression test for libc++ std::__1::unique_lock move constructor mangling
; (_ZNSt3__111unique_lockINS_5mutexEEC2EOS2_): unlocking the moved-to guard
; releases the mutex, so the subsequent write to @shared is unprotected.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@mtx = global [40 x i8] zeroinitializer, align 8
@shared = global i32 0, align 4

declare void @_ZNSt3__111unique_lockINS_5mutexEEC2ERS1_(ptr, ptr)
declare void @_ZNSt3__111unique_lockINS_5mutexEEC2EOS2_(ptr, ptr)
declare void @_ZNSt3__111unique_lockINS_5mutexEE6unlockEv(ptr)
declare void @_ZNSt3__111unique_lockINS_5mutexEED2Ev(ptr)

define i32 @main() {
  %a = alloca [16 x i8], align 8
  %b = alloca [16 x i8], align 8
  call void @_ZNSt3__111unique_lockINS_5mutexEEC2ERS1_(ptr %a, ptr @mtx)
  call void @_ZNSt3__111unique_lockINS_5mutexEEC2EOS2_(ptr %b, ptr %a)
  call void @_ZNSt3__111unique_lockINS_5mutexEE6unlockEv(ptr %b)
  store i32 1, ptr @shared, align 4
  call void @_ZNSt3__111unique_lockINS_5mutexEED2Ev(ptr %b)
  call void @_ZNSt3__111unique_lockINS_5mutexEED2Ev(ptr %a)
  ret i32 0
}
