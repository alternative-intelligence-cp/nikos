; llvm.memset to zero with a run-time length between 0 and 8 over a slot that
; holds 12: the call may write nothing, so the slot may keep its value. The
; store that follows may be out of bounds.
target triple = "x86_64-unknown-linux-gnu"

@tab = global [10 x i32] zeroinitializer

declare i64 @src()

declare void @llvm.memset.p0.i64(ptr, i8, i64, i1)

define i32 @main() {
entry:
  %slot = alloca i64
  store i64 12, ptr %slot
  %n = call i64 @src()
  %c = icmp ule i64 %n, 8
  br i1 %c, label %ok, label %out

ok:
  call void @llvm.memset.p0.i64(ptr %slot, i8 0, i64 %n, i1 false)
  %i = load i64, ptr %slot
  %e = getelementptr [10 x i32], ptr @tab, i64 0, i64 %i
  store i32 1, ptr %e
  ret i32 0

out:
  ret i32 1
}
