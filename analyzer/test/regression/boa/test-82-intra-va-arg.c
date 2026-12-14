#include <stdarg.h>

int tab[10];

// A pointer read with va_arg comes from a memory the pointer analysis does
// not see
static int f(int n, ...) {
  va_list ap;
  va_start(ap, n);
  int* p = va_arg(ap, int*);
  va_end(ap);
  *p = 1;
  tab[12] = 1; // out of bounds
  return 0;
}

int main(void) {
  int x;
  return f(1, &x);
}
