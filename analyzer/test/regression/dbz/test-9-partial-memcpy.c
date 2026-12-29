// A 1-byte memcpy over the low byte of a stored pointer changes where
// the pointer points: the division must not be proven safe (upstream
// IKOS #345, program 2). The structure is 256-aligned so that the low
// byte of &s.a[0] is 4 and writing 0 makes p point to s.g.
struct blk { int g; int a[16]; };

static void* volatile sink;

int main(void) {
  struct blk s __attribute__((aligned(256)));
  int* p = &s.a[0];
  unsigned char z = 0;
  sink = &s; sink = &p; sink = &z;
  s.g = 1;
  __builtin_memcpy(&p, &z, 1); // p is now &s.g
  *p = 0;
  return 10 / s.g;
}
