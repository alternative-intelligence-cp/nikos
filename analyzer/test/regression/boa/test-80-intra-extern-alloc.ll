; A block returned by an allocator that is not in the bundle (the shape of a
; runtime's own allocator): a null check, a store in the block, then an
; out-of-bounds store. In intra-procedural mode, the pointer analysis has no
; target for %p: this is not a proof that %p points nowhere, and the last
; store must be checked.
target triple = "x86_64-pc-linux-gnu"

@tab = global [10 x i32] zeroinitializer, align 16

declare ptr @my_alloc(i64)

declare void @my_trap()

define i32 @main() {
entry:
  %p = call ptr @my_alloc(i64 16)
  %z = icmp eq ptr %p, null
  br i1 %z, label %fail, label %ok

fail:
  call void @my_trap()
  unreachable

ok:
  store i64 7, ptr %p, align 8
  %e = getelementptr [10 x i32], ptr @tab, i64 0, i64 12
  store i32 1, ptr %e, align 4
  ret i32 0
}
