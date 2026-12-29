; freeze of a defined value returns the value unchanged: masking the
; frozen %argc to 2 bits keeps the access inside the 4-element array.
target triple = "x86_64-pc-linux-gnu"

define i32 @main(i32 %argc, ptr %argv) {
entry:
  %arr = alloca [4 x i32], align 16
  %f = freeze i32 %argc
  %m = and i32 %f, 3
  %idx = sext i32 %m to i64
  %p = getelementptr inbounds [4 x i32], ptr %arr, i64 0, i64 %idx
  store i32 7, ptr %p, align 4
  %v = load i32, ptr %p, align 4
  ret i32 %v
}
