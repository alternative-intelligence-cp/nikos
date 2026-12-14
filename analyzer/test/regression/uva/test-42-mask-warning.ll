; A slot is read before any store and masked with a constant: this is reported
; as a warning and the analysis goes on. The store that follows may be out of
; bounds.
target triple = "x86_64-unknown-linux-gnu"

@a = global [10 x i32] zeroinitializer

declare i64 @src()

define i32 @main() {
entry:
  %slot = alloca i32
  %v = load i32, ptr %slot
  %m = and i32 %v, 63
  %i = call i64 @src()
  %e = getelementptr [10 x i32], ptr @a, i64 0, i64 %i
  store i32 1, ptr %e
  ret i32 %m
}
