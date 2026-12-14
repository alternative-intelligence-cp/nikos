#include <stdlib.h>

// An unknown function: the points-to set of its result is top
extern int* get(void);

int main(void) {
  int* p = get();
  int* q = (int*)realloc(p, 4 * sizeof(int));
  if (!q) {
    return 1;
  }
  q[0] = 1;
  free(q);
  return 0;
}
