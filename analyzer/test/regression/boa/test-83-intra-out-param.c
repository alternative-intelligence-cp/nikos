#include <stdlib.h>

int tab[10];

// strtol() writes a pointer through its second argument
int main(void) {
  char* end;
  long v = strtol("12x", &end, 10);
  tab[0] = *end;
  tab[12] = (int)v; // out of bounds
  return 0;
}
