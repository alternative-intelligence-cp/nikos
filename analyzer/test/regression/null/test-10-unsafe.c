// Upstream IKOS issue #330: malloc with a constant size can return NULL.
#include <stdlib.h>

int main(void) {
  int* p = (int*)malloc(16);
  p[0] = 1;
  free(p);
  return 0;
}
