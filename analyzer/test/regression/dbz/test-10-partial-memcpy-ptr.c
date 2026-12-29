// Copying 7 of the 8 bytes of a pointer after a constant byte
// assembles a different pointer: the destination must not inherit the
// source pointer offset (upstream IKOS #345, program 3). The structure
// is 256-aligned, so the assembled q is &s.g.
struct blk { int a[16]; int g; };

static void* volatile sink;

int main(void) {
  struct blk s __attribute__((aligned(256)));
  int* p = &s.a[0];
  int* q;
  unsigned char buf[8];
  sink = &p; sink = &q; sink = &buf;
  s.g = 1;
  buf[0] = 64;
  __builtin_memcpy(buf + 1, (unsigned char*)&p + 1, 7);
  __builtin_memcpy(&q, buf, 8); // q is &s.g
  *q = 0;
  return 10 / s.g;
}
