; Regression test for a guard destructor whose symbol cannot be decoded
; (libc++ ABI-tagged names):
; - worker writes @counter under an exclusive std::__1::lock_guard on @m;
; - _Z6lockedPv locks @m with a mixed
;   std::__1::scoped_lock<shared_lock<shared_mutex>, mutex> (a valid symbol:
;   the std::mutex enters the lockset) and writes @counter under it;
; - main locks @m with the same guard, destroys the guard, and writes @counter.
; The destructor's symbol is deliberately not demanglable: its second template
; argument is the undefined substitution S9_. It stands for any symbol the
; host demangler cannot decode. A destructor must release the guard's mutexes
; whatever it wraps: the write in main is unprotected and must warn. The write
; in _Z6lockedPv is protected: it shows that the constructor did lock @m, so
; that main's warning can only come from the destructor.
; (Before, such a destructor wrapping a std::shared_lock first was ignored, @m
; stayed in the lockset and the write after it was reported as protected.)
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@sm = global [168 x i8] zeroinitializer, align 8
@m = global [40 x i8] zeroinitializer, align 8
@counter = global i32 0, align 4

declare void @_ZNSt3__110lock_guardINS_5mutexEEC2B8ne200100ERS1_(ptr, ptr)
declare void @_ZNSt3__110lock_guardINS_5mutexEED2B8ne200100Ev(ptr)
declare void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr, ptr)
declare void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr)
declare void @_ZNSt3__111scoped_lockIJNS_11shared_lockINS_12shared_mutexEEENS_5mutexEEEC2B8ne200100ERS3_RS4_(ptr, ptr, ptr)
declare void @_ZNSt3__111scoped_lockIJNS_11shared_lockINS_12shared_mutexEEES9_EED2B8ne200100Ev(ptr)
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

define ptr @_Z6lockedPv(ptr %arg) {
  %r = alloca [16 x i8], align 8
  %g = alloca [16 x i8], align 8
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr %r, ptr @sm)
  call void @_ZNSt3__111scoped_lockIJNS_11shared_lockINS_12shared_mutexEEENS_5mutexEEEC2B8ne200100ERS3_RS4_(ptr %g, ptr %r, ptr @m)
  store i32 1, ptr @counter, align 4
  call void @_ZNSt3__111scoped_lockIJNS_11shared_lockINS_12shared_mutexEEES9_EED2B8ne200100Ev(ptr %g)
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr %r)
  ret ptr null
}

define i32 @main() {
  %t = alloca i64, align 8
  %r = alloca [16 x i8], align 8
  %g = alloca [16 x i8], align 8
  %rc = call i32 @pthread_create(ptr %t, ptr null, ptr @_Z6workerPv, ptr null)
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEEC2B8ne200100ERS1_NS_12defer_lock_tE(ptr %r, ptr @sm)
  call void @_ZNSt3__111scoped_lockIJNS_11shared_lockINS_12shared_mutexEEENS_5mutexEEEC2B8ne200100ERS3_RS4_(ptr %g, ptr %r, ptr @m)
  call void @_ZNSt3__111scoped_lockIJNS_11shared_lockINS_12shared_mutexEEES9_EED2B8ne200100Ev(ptr %g)
  call void @_ZNSt3__111shared_lockINS_12shared_mutexEED2B8ne200100Ev(ptr %r)
  store i32 2, ptr @counter, align 4
  %h = load i64, ptr %t, align 8
  %jr = call i32 @pthread_join(i64 %h, ptr null)
  ret i32 0
}
