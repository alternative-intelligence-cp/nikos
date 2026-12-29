; Inserting a poison element is defined in LLVM (only that lane is
; poison). It must not make the rest of the function unreachable: the
; out-of-bounds store below (lane 3 is %argc + 3) must be reported
; (upstream IKOS #348).
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

define i32 @main(i32 %argc, ptr %argv) {
entry:
  %arr = alloca [4 x i32], align 16
  %x = add i32 %argc, 3
  %v = insertelement <4 x i32> <i32 1, i32 2, i32 3, i32 0>, i32 %x, i32 3
  %v2 = insertelement <4 x i32> %v, i32 poison, i32 1
  %i = extractelement <4 x i32> %v2, i32 3
  %idx = sext i32 %i to i64
  %p = getelementptr inbounds [4 x i32], ptr %arr, i64 0, i64 %idx
  store volatile i32 7, ptr %p, align 4
  ret i32 %i
}
