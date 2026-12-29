// A byte store over the low byte of a stored pointer changes where the
// pointer points: the division must not be proven safe (upstream
// IKOS #345, program 1). The structure is 256-aligned so that the low
// byte of &s.a[0] is 0 and writing 64 makes p point to s.g.
struct blk { int a[16]; int g; };

int main(void) {
  struct blk s __attribute__((aligned(256)));
  int* p = &s.a[0];
  s.g = 1;
  ((unsigned char*)&p)[0] = 64; // p is now &s.g
  *p = 0;
  return 10 / s.g;
}
