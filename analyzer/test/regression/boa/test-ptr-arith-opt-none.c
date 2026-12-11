void run(int* p) {
  int* q = p + 1;
  (void)q;
}

int main(void) {
  int a = 0;
  void (*fn)(int*) = run;
  fn(&a);
  return 0;
}
