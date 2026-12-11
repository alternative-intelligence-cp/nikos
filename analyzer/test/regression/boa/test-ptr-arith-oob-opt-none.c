void run(int* p) {
  int* q = p + 1;
  *q = 42;
}

int main(void) {
  int a = 0;
  void (*fn)(int*) = run;
  fn(&a);
  return a;
}
