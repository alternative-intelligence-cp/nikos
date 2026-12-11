; Regression test for invoke exception edges in ConcurrencyChecker with libc++
; ABI-tagged lock_guard: when the constructor throws, the mutex is not acquired
; and the guard destructor never runs on the unwind path, so the write to
; @shared in the catch continuation is unprotected.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@mtx = global [40 x i8] zeroinitializer, align 8
@shared = global i32 0, align 4

declare i32 @__gxx_personality_v0(...)
declare ptr @__cxa_begin_catch(ptr)
declare void @__cxa_end_catch()
declare void @_ZNSt3__110lock_guardINS_5mutexEEC2B8ne200100ERS1_(ptr, ptr)
declare void @_ZNSt3__110lock_guardINS_5mutexEED2B8ne200100Ev(ptr)

define ptr @_Z6workerPv(ptr %arg) personality ptr @__gxx_personality_v0 {
entry:
  %g = alloca [8 x i8], align 8
  invoke void @_ZNSt3__110lock_guardINS_5mutexEEC2B8ne200100ERS1_(ptr %g, ptr @mtx)
          to label %normal unwind label %lpad

normal:
  store i32 1, ptr @shared, align 4
  call void @_ZNSt3__110lock_guardINS_5mutexEED2B8ne200100Ev(ptr %g)
  ret ptr null

lpad:
  %exc = landingpad { ptr, i32 }
          catch ptr null
  %p = extractvalue { ptr, i32 } %exc, 0
  %c = call ptr @__cxa_begin_catch(ptr %p)
  call void @__cxa_end_catch()
  store i32 2, ptr @shared, align 4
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
