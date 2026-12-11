define i32 @main() {
  %p = getelementptr i8, ptr undef, i64 4
  %v = load i32, ptr %p
  ret i32 %v
}
