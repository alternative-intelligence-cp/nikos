; A shufflevector with a poison operand is LLVM's canonical single-source
; shuffle. It must not make the rest of the function unreachable: the
; out-of-bounds store below (%e is 9, %arr has 4 elements) must be
; reported (upstream IKOS #347).
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

define i32 @main(i32 %argc, ptr %argv) {
entry:
  %arr = alloca [4 x i32], align 16
  %v = insertelement <4 x i32> <i32 1, i32 2, i32 5, i32 0>, i32 9, i32 3
  %rev = shufflevector <4 x i32> %v, <4 x i32> poison, <4 x i32> <i32 3, i32 2, i32 1, i32 0>
  %e = extractelement <4 x i32> %rev, i32 0
  %big = icmp ugt i32 %argc, 1000
  br i1 %big, label %oob, label %done
oob:
  %idx64 = sext i32 %e to i64
  %p = getelementptr inbounds [4 x i32], ptr %arr, i64 0, i64 %idx64
  store volatile i32 7, ptr %p, align 4
  br label %done
done:
  ret i32 %e
}
