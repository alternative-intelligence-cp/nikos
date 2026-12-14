// Writing a bit-field reads its storage unit, masks it, sets the new bits and
// writes the unit back. The unit is uninitialized at the first write: this is
// not the use of an uninitialized value.
#include <stdlib.h>

struct S {
  unsigned a : 3;
  unsigned b : 5;
  unsigned c : 12;
};

int main(int argc, char** argv) {
  struct S s;
  s.a = 1;
  s.b = (unsigned)argc;
  s.c = 300;

  struct S* p = (struct S*)malloc(sizeof(struct S));
  if (p == NULL) {
    return 1;
  }
  p->c = (unsigned)argc;
  p->a = 2;
  p->b = 3;

  int r = (int)(s.a + s.b + s.c + p->a + p->b + p->c);
  free(p);
  return r;
}
