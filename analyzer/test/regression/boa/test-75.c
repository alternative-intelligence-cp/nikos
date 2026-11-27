// A constant-size memset whose fill value is a variable known to be 0
// (upstream IKOS issue #340). The cells of buf must become 0, so
// a[buf[1] + 9] reads a[9], in bounds. The safe verdict needs the fill
// value's interval: with a non-zero value in it, mem_set forgets the cells
// and the read gets a warning; without the memset, it reads a[14].
#include <string.h>

extern int __ikos_nondet_int(void);

int a[10];

int main(void) {
  char buf[4];
  buf[0] = 5;
  buf[1] = 5;
  buf[2] = 5;
  buf[3] = 5;
  int v = __ikos_nondet_int();
  if (v != 0) {
    return 0;
  }
  memset(buf, v, sizeof(buf));
  return a[buf[1] + 9];
}
