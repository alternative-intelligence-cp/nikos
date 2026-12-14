// memset to zero with a length that may be 0: the call may write nothing, so
// the index may keep its value. The write that follows may be out of bounds.
#include <string.h>

int a[10];

int main(int argc, char** argv) {
  long idx = 12;
  unsigned long n = (argc == 1) ? 0 : sizeof(idx);
  memset(&idx, 0, n); // n is 0 or 8
  a[idx] = 1;         // line 11: out of bounds if n is 0
  return 0;
}
