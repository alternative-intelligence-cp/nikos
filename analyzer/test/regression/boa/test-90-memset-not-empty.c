// memset to zero with a length that is not 0 (8 or 16) at the start of a
// structure of 16 bytes: the first member is zero afterwards, the second one
// may keep its value.
#include <string.h>

struct S {
  long first;
  long second;
};

int a[10];

int main(int argc, char** argv) {
  struct S s;
  s.first = 12;
  s.second = 12;
  unsigned long n = (argc == 1) ? sizeof(s.first) : sizeof(s);
  memset(&s, 0, n); // n is 8 or 16
  a[s.first] = 1;   // line 19: in bounds
  a[s.second] = 1;  // line 20: out of bounds if n is 8
  return 0;
}
