; extractelement/insertelement with a non-constant index used to abort
; the import ("unsupported operand to llvm extractelement"). The index
; is scaled to a byte offset, and the extracted (unknown) lane used as
; an array index is not provably in bounds.
target triple = "x86_64-pc-linux-gnu"

define i32 @main(i32 %argc, ptr %argv) {
entry:
  %arr = alloca [4 x i32], align 16
  %v = insertelement <4 x i32> <i32 1, i32 2, i32 3, i32 4>, i32 %argc, i32 0
  %i = and i32 %argc, 3
  %e = extractelement <4 x i32> %v, i32 %i
  %idx = sext i32 %e to i64
  %p = getelementptr inbounds [4 x i32], ptr %arr, i64 0, i64 %idx
  store i32 7, ptr %p, align 4
  ret i32 %e
}
