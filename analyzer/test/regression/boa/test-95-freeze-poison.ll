; freeze of poison is an arbitrary fixed value: used as an array index
; it is not provably in bounds. The importer lowers it to a nondet call.
target triple = "x86_64-pc-linux-gnu"

define i32 @main(i32 %argc, ptr %argv) {
entry:
  %arr = alloca [4 x i32], align 16
  %i = freeze i32 poison
  %idx = sext i32 %i to i64
  %p = getelementptr inbounds [4 x i32], ptr %arr, i64 0, i64 %idx
  store i32 7, ptr %p, align 4
  ret i32 %i
}
