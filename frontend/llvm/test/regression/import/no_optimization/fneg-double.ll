; The unary minus on a double is an llvm fneg instruction, which the
; importer lowers to an fsub from -0.0 (upstream IKOS #197).
;
; Generated with `clang -S -emit-llvm -g -O0 -Xclang
; -disable-O0-optnone` from:
;
;   int main() {
;     double y = 10.0F;
;     return (int)(-y);
;   }
;
; CHECK-LABEL: Bundle
; CHECK: target-endianness = little-endian
; CHECK: target-pointer-size = 64 bits
; CHECK: target-triple = x86_64-pc-linux-gnu
; CHECK: define si32 @main() {
; CHECK:   double %4 = -0.0E+0 fsub %3
; CHECK:   si32 %5 = fptosi %4
; CHECK:   return %5

; ModuleID = 'fneg-double.c'
source_filename = "fneg-double.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

; Function Attrs: noinline nounwind uwtable
define dso_local i32 @main() #0 !dbg !12 {
  %1 = alloca i32, align 4
  %2 = alloca double, align 8
  store i32 0, ptr %1, align 4
    #dbg_declare(ptr %2, !15, !DIExpression(), !17)
  store double 1.000000e+01, ptr %2, align 8, !dbg !17
  %3 = load double, ptr %2, align 8, !dbg !18
  %4 = fneg double %3, !dbg !19
  %5 = fptosi double %4 to i32, !dbg !20
  ret i32 %5, !dbg !21
}

attributes #0 = { noinline nounwind uwtable "frame-pointer"="all" "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cmov,+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!4, !5, !6, !7, !8, !9, !10}
!llvm.ident = !{!11}

!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "Ubuntu clang version 20.1.8 (2ubuntu8)", isOptimized: false, runtimeVersion: 0, emissionKind: FullDebug, retainedTypes: !2, splitDebugInlining: false, nameTableKind: None)
!1 = !DIFile(filename: "fneg-double.c", directory: ".", checksumkind: CSK_MD5, checksum: "4f7500b0bdd40071ef07f497b013720b")
!2 = !{!3}
!3 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
!4 = !{i32 7, !"Dwarf Version", i32 5}
!5 = !{i32 2, !"Debug Info Version", i32 3}
!6 = !{i32 1, !"wchar_size", i32 4}
!7 = !{i32 8, !"PIC Level", i32 2}
!8 = !{i32 7, !"PIE Level", i32 2}
!9 = !{i32 7, !"uwtable", i32 2}
!10 = !{i32 7, !"frame-pointer", i32 2}
!11 = !{!"Ubuntu clang version 20.1.8 (2ubuntu8)"}
!12 = distinct !DISubprogram(name: "main", scope: !1, file: !1, line: 2, type: !13, scopeLine: 2, spFlags: DISPFlagDefinition, unit: !0, retainedNodes: !14)
!13 = !DISubroutineType(types: !2)
!14 = !{}
!15 = !DILocalVariable(name: "y", scope: !12, file: !1, line: 3, type: !16)
!16 = !DIBasicType(name: "double", size: 64, encoding: DW_ATE_float)
!17 = !DILocation(line: 3, column: 10, scope: !12)
!18 = !DILocation(line: 4, column: 17, scope: !12)
!19 = !DILocation(line: 4, column: 16, scope: !12)
!20 = !DILocation(line: 4, column: 10, scope: !12)
!21 = !DILocation(line: 4, column: 3, scope: !12)
