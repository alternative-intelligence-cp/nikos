// Three-way rotation of loop-carried values: the phi copies form a
// cycle of length 3, which the parallel-copy lowering must break with
// temporaries (upstream IKOS #346).
extern int __ikos_nondet_int(void);

int main(void) {
  int a = 1, b = 2, c = 3;
  while (__ikos_nondet_int()) {
    int t = a;
    a = b;
    b = c;
    c = t;
  }
  int x = 100 / (a - 2); // a == 2 after one trip
  int y = 100 / (b - 3); // b == 3 after one trip
  int z = 100 / (c - 1); // c == 1 after one trip
  return x + y + z;
}
