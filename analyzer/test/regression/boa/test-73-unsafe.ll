; The address of an alloca passed as a variadic argument of an external function must make
; the alloca's contents unknown after the call (upstream IKOS #294's class).
target triple = "x86_64-pc-linux-gnu"

@tab = global [10 x i32] zeroinitializer, align 16

declare i32 @read_values(i32, ...)

define i32 @main() {
entry:
  %n = alloca i32, align 4
  store i32 0, ptr %n, align 4
  %r = call i32 (i32, ...) @read_values(i32 1, ptr %n)
  %v = load i32, ptr %n, align 4
  %idx = sext i32 %v to i64
  %slot = getelementptr inbounds [10 x i32], ptr @tab, i64 0, i64 %idx
  store i32 1, ptr %slot, align 4
  ret i32 0
}
