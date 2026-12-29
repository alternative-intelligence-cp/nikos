; A getelementptr index narrower than 64 bits is sign-extended by LLVM,
; whatever the sign of its type. Here the index is the i8 load of an
; `unsigned char` (ui8 in AR): with k == 255 the index is -1 and the read
; on line 4 of the C source is out of bounds (upstream IKOS #349).
;
; Generated with `clang -S -emit-llvm -g -O0 -Xclang -disable-O0-optnone`
; from the following source (test-93-gep-narrow-index.c), then edited so
; that the getelementptr takes the i8 load directly instead of the zext
; to i64 clang emits (valid IR that a non-clang frontend can produce):
;
;   int f(int x) {
;     char lbuf[300] = {0};
;     unsigned char k = (unsigned char)x;
;     return lbuf[k];
;   }
;   int main(void) { return f(255) & 1; }
;
; ModuleID = 'test-93-gep-narrow-index.c'
source_filename = "test-93-gep-narrow-index.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

; Function Attrs: noinline nounwind uwtable
define dso_local i32 @f(i32 noundef %0) #0 !dbg !12 {
  %2 = alloca i32, align 4
  %3 = alloca [300 x i8], align 16
  %4 = alloca i8, align 1
  store i32 %0, ptr %2, align 4
    #dbg_declare(ptr %2, !17, !DIExpression(), !18)
    #dbg_declare(ptr %3, !19, !DIExpression(), !24)
  call void @llvm.memset.p0.i64(ptr align 16 %3, i8 0, i64 300, i1 false), !dbg !24
    #dbg_declare(ptr %4, !25, !DIExpression(), !26)
  %5 = load i32, ptr %2, align 4, !dbg !27
  %6 = trunc i32 %5 to i8, !dbg !28
  store i8 %6, ptr %4, align 1, !dbg !26
  %7 = load i8, ptr %4, align 1, !dbg !29
  %8 = zext i8 %7 to i64, !dbg !30
  %9 = getelementptr nuw [300 x i8], ptr %3, i64 0, i8 %7, !dbg !30
  %10 = load i8, ptr %9, align 1, !dbg !30
  %11 = sext i8 %10 to i32, !dbg !30
  ret i32 %11, !dbg !31
}

; Function Attrs: nocallback nofree nounwind willreturn memory(argmem: write)
declare void @llvm.memset.p0.i64(ptr nocapture writeonly, i8, i64, i1 immarg) #1

; Function Attrs: noinline nounwind uwtable
define dso_local i32 @main() #0 !dbg !32 {
  %1 = alloca i32, align 4
  store i32 0, ptr %1, align 4
  %2 = call i32 @f(i32 noundef 255), !dbg !35
  %3 = and i32 %2, 1, !dbg !36
  ret i32 %3, !dbg !37
}

attributes #0 = { noinline nounwind uwtable "frame-pointer"="all" "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cmov,+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #1 = { nocallback nofree nounwind willreturn memory(argmem: write) }

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!4, !5, !6, !7, !8, !9, !10}
!llvm.ident = !{!11}

!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "Ubuntu clang version 20.1.8 (2ubuntu8)", isOptimized: false, runtimeVersion: 0, emissionKind: FullDebug, retainedTypes: !2, splitDebugInlining: false, nameTableKind: None)
!1 = !DIFile(filename: "test-93-gep-narrow-index.c", directory: "/tmp/nikos-repro.BEf15w/gepgen", checksumkind: CSK_MD5, checksum: "a09d79ba1d139c5577eef6a63eaaefb9")
!2 = !{!3}
!3 = !DIBasicType(name: "unsigned char", size: 8, encoding: DW_ATE_unsigned_char)
!4 = !{i32 7, !"Dwarf Version", i32 5}
!5 = !{i32 2, !"Debug Info Version", i32 3}
!6 = !{i32 1, !"wchar_size", i32 4}
!7 = !{i32 8, !"PIC Level", i32 2}
!8 = !{i32 7, !"PIE Level", i32 2}
!9 = !{i32 7, !"uwtable", i32 2}
!10 = !{i32 7, !"frame-pointer", i32 2}
!11 = !{!"Ubuntu clang version 20.1.8 (2ubuntu8)"}
!12 = distinct !DISubprogram(name: "f", scope: !1, file: !1, line: 1, type: !13, scopeLine: 1, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition, unit: !0, retainedNodes: !16)
!13 = !DISubroutineType(types: !14)
!14 = !{!15, !15}
!15 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
!16 = !{}
!17 = !DILocalVariable(name: "x", arg: 1, scope: !12, file: !1, line: 1, type: !15)
!18 = !DILocation(line: 1, column: 11, scope: !12)
!19 = !DILocalVariable(name: "lbuf", scope: !12, file: !1, line: 2, type: !20)
!20 = !DICompositeType(tag: DW_TAG_array_type, baseType: !21, size: 2400, elements: !22)
!21 = !DIBasicType(name: "char", size: 8, encoding: DW_ATE_signed_char)
!22 = !{!23}
!23 = !DISubrange(count: 300)
!24 = !DILocation(line: 2, column: 8, scope: !12)
!25 = !DILocalVariable(name: "k", scope: !12, file: !1, line: 3, type: !3)
!26 = !DILocation(line: 3, column: 17, scope: !12)
!27 = !DILocation(line: 3, column: 36, scope: !12)
!28 = !DILocation(line: 3, column: 21, scope: !12)
!29 = !DILocation(line: 4, column: 15, scope: !12)
!30 = !DILocation(line: 4, column: 10, scope: !12)
!31 = !DILocation(line: 4, column: 3, scope: !12)
!32 = distinct !DISubprogram(name: "main", scope: !1, file: !1, line: 6, type: !33, scopeLine: 6, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition, unit: !0)
!33 = !DISubroutineType(types: !34)
!34 = !{!15}
!35 = !DILocation(line: 6, column: 25, scope: !32)
!36 = !DILocation(line: 6, column: 32, scope: !32)
!37 = !DILocation(line: 6, column: 18, scope: !32)
