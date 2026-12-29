// Phi nodes that read each other (a swap of loop-carried values) must be
// lowered as a parallel copy. With sequential copies, b never changed
// and the second division was proven safe (upstream IKOS #346).
extern int __ikos_nondet_int(void);

int main(void) {
  int a = 1, b = 2;
  while (__ikos_nondet_int()) {
    int t = a;
    a = b;
    b = t;
  }
  int x = 100 / (a - 2); // a == 2 after one trip
  int y = 100 / (b - 1); // b == 1 after one trip
  return x + y;
}
