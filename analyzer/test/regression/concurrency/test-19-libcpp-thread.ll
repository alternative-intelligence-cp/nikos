; Regression test for libc++ std::__1::thread spawn/join manglings.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@shared = global i32 0, align 4

declare void @_ZNSt3__16threadC2IRFvvEJEvEEOT_DpOT0_(ptr, ptr)
declare void @_ZNSt3__16thread4joinEv(ptr)

define void @_Z6workerv() {
  store i32 2, ptr @shared, align 4
  ret void
}

define i32 @main() {
  %t = alloca i64, align 8
  call void @_ZNSt3__16threadC2IRFvvEJEvEEOT_DpOT0_(ptr %t, ptr @_Z6workerv)
  store i32 1, ptr @shared, align 4
  call void @_ZNSt3__16thread4joinEv(ptr %t)
  %v = load i32, ptr @shared, align 4
  ret i32 %v
}
