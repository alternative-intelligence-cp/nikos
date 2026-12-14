// memset to zero with a length of 0 or 8 at the start of a structure of 16
// bytes: the second member is never written and keeps its value. The second
// write is out of bounds whatever the length is.
#include <string.h>

struct S {
  long first;
  long second;
};

int a[10];

int main(int argc, char** argv) {
  struct S s;
  s.first = 3;
  s.second = 12;
  unsigned long n = (argc == 1) ? 0 : sizeof(s.first);
  memset(&s, 0, n); // n is 0 or 8
  a[s.first] = 1;   // line 19: in bounds (0 or 3)
  a[s.second] = 1;  // line 20: out of bounds
  return 0;
}
