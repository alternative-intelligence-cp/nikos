#include <stdlib.h>

int tab[10];

// The result of a function that is not in the bundle is an unknown pointer.
// In intra-procedural mode, the path where it is not null is reachable.
int main(void) {
  char* s = getenv("HOME");
  if (s == NULL) {
    return 1;
  }
  tab[12] = 1; // out of bounds
  return 0;
}
