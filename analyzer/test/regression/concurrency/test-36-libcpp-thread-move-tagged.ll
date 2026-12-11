; Regression test for the libc++ std::__1::thread move constructor with the
; ABI tag that libc++ 20 puts on it (_ZNSt3__16threadC2B8ne200100EOS0_). Only
; the first constructor starts a thread; the move constructor must not be
; modelled as a second thread creation. After b.join() no thread is running,
; so the write to @shared is sequential.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@shared = global i32 0, align 4

declare void @_ZNSt3__16threadC2IRFvvEJETnNS_9enable_ifIXntsr7is_sameIu14__remove_cvrefIT_ES0_EE5valueEiE4typeELi0EEEOS5_DpOT0_(ptr, ptr)
declare void @_ZNSt3__16threadC2B8ne200100EOS0_(ptr, ptr)
declare void @_ZNSt3__16thread4joinEv(ptr)
declare void @_ZNSt3__16threadD1Ev(ptr)

define void @_Z6workerv() {
  ret void
}

define i32 @main() {
  %a = alloca i64, align 8
  %b = alloca i64, align 8
  call void @_ZNSt3__16threadC2IRFvvEJETnNS_9enable_ifIXntsr7is_sameIu14__remove_cvrefIT_ES0_EE5valueEiE4typeELi0EEEOS5_DpOT0_(ptr %a, ptr @_Z6workerv)
  call void @_ZNSt3__16threadC2B8ne200100EOS0_(ptr %b, ptr %a)
  call void @_ZNSt3__16thread4joinEv(ptr %b)
  store i32 1, ptr @shared, align 4
  call void @_ZNSt3__16threadD1Ev(ptr %b)
  call void @_ZNSt3__16threadD1Ev(ptr %a)
  ret i32 0
}
