target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-i256:256-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

; CHECK-LABEL: Bundle
; CHECK: target-endianness = little-endian
; CHECK: target-pointer-size = 64 bits
; CHECK: define si32 @main()

declare { i256, i1 } @llvm.sadd.with.overflow.i256(i256, i256)

define i32 @main() {
  %r = call { i256, i1 } @llvm.sadd.with.overflow.i256(i256 1, i256 2)
  %o = extractvalue { i256, i1 } %r, 1
  %z = zext i1 %o to i32
  ret i32 %z
}
