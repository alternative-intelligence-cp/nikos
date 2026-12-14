; Regression test for a guard constructor whose symbol cannot be decoded
; (libc++ ABI-tagged names): worker and main each write @counter under a
; std::__1::lock_guard whose template argument is the undefined substitution
; S9_, so the symbols are deliberately not demanglable. They stand for any
; symbol the host demangler cannot decode.
; It is unknown what such a guard wraps (it may be a std::shared_lock, which
; holds only a reader lock), so its constructor must add no mutex to the
; lockset: both writes must warn.
; (Before, an undecodable guard was taken for an exclusive lock and both writes
; were reported as protected.)
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@m = global [168 x i8] zeroinitializer, align 8
@counter = global i32 0, align 4

declare void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_(ptr, ptr)
declare void @_ZNSt3__110lock_guardIS9_ED2B8ne200100Ev(ptr)
declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i32 @pthread_join(i64, ptr)

define ptr @_Z6workerPv(ptr %arg) {
  %g = alloca [8 x i8], align 8
  call void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_(ptr %g, ptr @m)
  %v = load i32, ptr @counter, align 4
  %inc = add nsw i32 %v, 1
  store i32 %inc, ptr @counter, align 4
  call void @_ZNSt3__110lock_guardIS9_ED2B8ne200100Ev(ptr %g)
  ret ptr null
}

define i32 @main() {
  %t = alloca i64, align 8
  %g = alloca [8 x i8], align 8
  %rc = call i32 @pthread_create(ptr %t, ptr null, ptr @_Z6workerPv, ptr null)
  call void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_(ptr %g, ptr @m)
  %v = load i32, ptr @counter, align 4
  %inc = add nsw i32 %v, 1
  store i32 %inc, ptr @counter, align 4
  call void @_ZNSt3__110lock_guardIS9_ED2B8ne200100Ev(ptr %g)
  %h = load i64, ptr %t, align 8
  %jr = call i32 @pthread_join(i64 %h, ptr null)
  ret i32 0
}
