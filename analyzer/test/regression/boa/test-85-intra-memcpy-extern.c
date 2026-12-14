#include <string.h>

extern void* source(void);

int tab[10];

// A pointer copied from a memory that is not in the bundle
int main(void) {
  char* p;
  memcpy(&p, source(), sizeof(p));
  if (p) {
    tab[0] = p[0];
  }
  tab[12] = 1; // out of bounds
  return 0;
}
