; Regression test for a guard whose symbol cannot be decoded and which adopts
; a mutex that is already held (libc++ ABI-tagged names):
; - worker writes @counter under an exclusive std::__1::lock_guard on @m;
; - main locks @m with std::__1::mutex::lock(), hands it to a
;   std::__1::lock_guard constructed with std::adopt_lock, destroys the guard,
;   and writes @counter.
; The guard's template argument is the undefined substitution S9_, so its
; symbols are deliberately not demanglable. They stand for any symbol the host
; demangler cannot decode. The guard's destructor unlocks @m, so the write
; after it is unprotected and must warn: a mutex adopted by a guard that cannot
; be decoded must leave the lockset when the guard releases it.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@m = global [40 x i8] zeroinitializer, align 8
@counter = global i32 0, align 4

declare void @_ZNSt3__15mutex4lockEv(ptr)
declare void @_ZNSt3__110lock_guardINS_5mutexEEC2B8ne200100ERS1_(ptr, ptr)
declare void @_ZNSt3__110lock_guardINS_5mutexEED2B8ne200100Ev(ptr)
declare void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_NS_12adopt_lock_tE(ptr, ptr)
declare void @_ZNSt3__110lock_guardIS9_ED2B8ne200100Ev(ptr)
declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i32 @pthread_join(i64, ptr)

define ptr @_Z6workerPv(ptr %arg) {
  %g = alloca [8 x i8], align 8
  call void @_ZNSt3__110lock_guardINS_5mutexEEC2B8ne200100ERS1_(ptr %g, ptr @m)
  %v = load i32, ptr @counter, align 4
  %inc = add nsw i32 %v, 1
  store i32 %inc, ptr @counter, align 4
  call void @_ZNSt3__110lock_guardINS_5mutexEED2B8ne200100Ev(ptr %g)
  ret ptr null
}

define i32 @main() {
  %t = alloca i64, align 8
  %g = alloca [8 x i8], align 8
  %rc = call i32 @pthread_create(ptr %t, ptr null, ptr @_Z6workerPv, ptr null)
  call void @_ZNSt3__15mutex4lockEv(ptr @m)
  call void @_ZNSt3__110lock_guardIS9_EC2B8ne200100ERS9_NS_12adopt_lock_tE(ptr %g, ptr @m)
  call void @_ZNSt3__110lock_guardIS9_ED2B8ne200100Ev(ptr %g)
  store i32 2, ptr @counter, align 4
  %h = load i64, ptr %t, align 8
  %jr = call i32 @pthread_join(i64 %h, ptr null)
  ret i32 0
}
