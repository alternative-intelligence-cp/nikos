; The address of an alloca passed through an indirect call whose callees are
; external functions must make the alloca's contents unknown after the call
; (upstream IKOS #294's class). The callee set is known, so the call itself
; raises no alarm; only the store through the loaded index can.
target triple = "x86_64-pc-linux-gnu"

@tab = global [10 x i32] zeroinitializer, align 16

declare i1 @pick()
declare void @fill_a(ptr)
declare void @fill_b(ptr)

define i32 @main() {
entry:
  %n = alloca i32, align 4
  store i32 0, ptr %n, align 4
  %c = call i1 @pick()
  %fp = select i1 %c, ptr @fill_a, ptr @fill_b
  call void %fp(ptr %n)
  %v = load i32, ptr %n, align 4
  %idx = sext i32 %v to i64
  %slot = getelementptr inbounds [10 x i32], ptr @tab, i64 0, i64 %idx
  store i32 1, ptr %slot, align 4
  ret i32 0
}
