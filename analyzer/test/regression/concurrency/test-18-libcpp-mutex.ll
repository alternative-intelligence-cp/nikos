; Regression test for libc++ std::__1::mutex and std::__1::lock_guard manglings.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@mtx = global [40 x i8] zeroinitializer, align 8

declare void @_ZNSt3__15mutex4lockEv(ptr)
declare void @_ZNSt3__15mutex6unlockEv(ptr)
declare void @_ZNSt3__110lock_guardINS_5mutexEEC2ERS1_(ptr, ptr)
declare void @_ZNSt3__110lock_guardINS_5mutexEED2Ev(ptr)

define i32 @main() {
  %g = alloca ptr, align 8
  call void @_ZNSt3__15mutex4lockEv(ptr @mtx)
  call void @_ZNSt3__110lock_guardINS_5mutexEEC2ERS1_(ptr %g, ptr @mtx)
  call void @_ZNSt3__110lock_guardINS_5mutexEED2Ev(ptr %g)
  call void @_ZNSt3__15mutex6unlockEv(ptr @mtx)
  ret i32 0
}
