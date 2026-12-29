// An address assembled byte by byte with memset, in a structure that
// also holds a stored pointer, must not be refined to that stored
// pointer (upstream IKOS #345, program 4).
#include <stdint.h>

struct blk { int a[16]; int g; };
struct rec { int* p; unsigned char buf[8]; };

static void* volatile sink;

int main(void) {
  struct blk s;
  struct rec x;
  sink = &x;
  s.g = 1;
  x.p = &s.a[0];
  uintptr_t a = (uintptr_t)&s.g;
  for (unsigned i = 0; i < 8; i++)
    __builtin_memset(x.buf + i, (int)((a >> (8 * i)) & 0xff), 1);
  int* q = *(int**)x.buf; // q is &s.g
  *q = 0;
  return 10 / s.g;
}
