; extractelement with a non-constant index: the importer casts the
; index to the size type and scales it by the element size to a byte
; offset, instead of rejecting the instruction.
;
; CHECK-LABEL: Bundle
; CHECK: target-endianness = little-endian
; CHECK: target-pointer-size = 64 bits
; CHECK: target-triple = x86_64-pc-linux-gnu
; CHECK: define si32 @main(si32 %argc, opaque* %argv) {
; CHECK:   <4 x si32> %v = insertelement <1, 2, 3, 4>, 0, %argc
; CHECK:   si32 %i = %argc sand 3
; CHECK:   si64 %1 = sext %i
; CHECK:   ui64 %2 = bitcast %1
; CHECK:   ui64 %3 = %2 umul 4
; CHECK:   si32 %e = extractelement %v, %3
; CHECK:   return %e

target triple = "x86_64-pc-linux-gnu"

define i32 @main(i32 %argc, ptr %argv) {
entry:
  %v = insertelement <4 x i32> <i32 1, i32 2, i32 3, i32 4>, i32 %argc, i32 0
  %i = and i32 %argc, 3
  %e = extractelement <4 x i32> %v, i32 %i
  ret i32 %e
}
