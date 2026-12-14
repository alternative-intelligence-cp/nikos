; Regression test for a guard whose symbol cannot be decoded and whose release
; the function does not see (libc++ ABI-tagged names):
; - worker writes @counter under an exclusive std::__1::lock_guard on @m;
; - main locks @m with std::__1::mutex::lock(), hands it to a
;   std::__1::unique_lock constructed with std::adopt_lock, moves the guard
;   into _Z7consumePv, which destroys it and so unlocks @m, and writes
;   @counter: a data race;
; - _Z9heapGuardPv does the same with a guard allocated with operator new and
;   destroyed by _Z7destroyPv (the shape of std::unique_ptr::reset());
; - _Z8adoptArgPv adopts @m into a guard it is given by pointer, and writes;
; - _Z7relocksPv constructs a deferred std::__1::unique_lock on @m, calls
;   lock() on it, and writes.
; The guards' template argument is the undefined substitution S9_, so their
; symbols are deliberately not demanglable. They stand for any symbol the host
; demangler cannot decode. The analysis works inside one function: it does not
; see a callee release the guard. A mutex adopted by such a guard must leave
; the exclusive lockset at once, and lock() on such a guard must add no mutex
; to it: every one of these writes must warn.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@m = global [40 x i8] zeroinitializer, align 8
@counter = global i32 0, align 4

declare void @_ZNSt3__15mutex4lockEv(ptr)
declare void @_ZNSt3__110lock_guardINS_5mutexEEC2B8ne200100ERS1_(ptr, ptr)
declare void @_ZNSt3__110lock_guardINS_5mutexEED2B8ne200100Ev(ptr)
declare void @_ZNSt3__111unique_lockIS9_EC2B8ne200100ERS9_NS_12adopt_lock_tE(ptr, ptr)
declare void @_ZNSt3__111unique_lockIS9_EC2B8ne200100ERS9_NS_12defer_lock_tE(ptr, ptr)
declare void @_ZNSt3__111unique_lockIS9_EC2B8ne200100EOS0_(ptr, ptr)
declare void @_ZNSt3__111unique_lockIS9_E4lockB8ne200100Ev(ptr)
declare void @_ZNSt3__111unique_lockIS9_ED2B8ne200100Ev(ptr)
declare ptr @_Znwm(i64)
declare void @_ZdlPv(ptr)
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

define void @_Z7consumePv(ptr %l) noinline {
  %mine = alloca [16 x i8], align 8
  call void @_ZNSt3__111unique_lockIS9_EC2B8ne200100EOS0_(ptr %mine, ptr %l)
  call void @_ZNSt3__111unique_lockIS9_ED2B8ne200100Ev(ptr %mine)
  ret void
}

define void @_Z7destroyPv(ptr %l) noinline {
  call void @_ZNSt3__111unique_lockIS9_ED2B8ne200100Ev(ptr %l)
  call void @_ZdlPv(ptr %l)
  ret void
}

define ptr @_Z9heapGuardPv(ptr %arg) {
  %h = call ptr @_Znwm(i64 16)
  call void @_ZNSt3__15mutex4lockEv(ptr @m)
  call void @_ZNSt3__111unique_lockIS9_EC2B8ne200100ERS9_NS_12adopt_lock_tE(ptr %h, ptr @m)
  call void @_Z7destroyPv(ptr %h)
  store i32 3, ptr @counter, align 4
  ret ptr null
}

define ptr @_Z8adoptArgPv(ptr %gp) {
  call void @_ZNSt3__15mutex4lockEv(ptr @m)
  call void @_ZNSt3__111unique_lockIS9_EC2B8ne200100ERS9_NS_12adopt_lock_tE(ptr %gp, ptr @m)
  store i32 4, ptr @counter, align 4
  ret ptr null
}

define ptr @_Z7relocksPv(ptr %arg) {
  %ul = alloca [16 x i8], align 8
  call void @_ZNSt3__111unique_lockIS9_EC2B8ne200100ERS9_NS_12defer_lock_tE(ptr %ul, ptr @m)
  call void @_ZNSt3__111unique_lockIS9_E4lockB8ne200100Ev(ptr %ul)
  store i32 5, ptr @counter, align 4
  call void @_ZNSt3__111unique_lockIS9_ED2B8ne200100Ev(ptr %ul)
  ret ptr null
}

define i32 @main() {
  %t = alloca i64, align 8
  %ul = alloca [16 x i8], align 8
  %rc = call i32 @pthread_create(ptr %t, ptr null, ptr @_Z6workerPv, ptr null)
  call void @_ZNSt3__15mutex4lockEv(ptr @m)
  call void @_ZNSt3__111unique_lockIS9_EC2B8ne200100ERS9_NS_12adopt_lock_tE(ptr %ul, ptr @m)
  call void @_Z7consumePv(ptr %ul)
  store i32 2, ptr @counter, align 4
  call void @_ZNSt3__111unique_lockIS9_ED2B8ne200100Ev(ptr %ul)
  %h = load i64, ptr %t, align 8
  %jr = call i32 @pthread_join(i64 %h, ptr null)
  ret i32 0
}
