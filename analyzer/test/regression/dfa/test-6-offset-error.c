#include <stdlib.h>
int main(void) {
  char *p = (char *)malloc(16);
  if (!p) return 0;
  free(p + 1);
  return 0;
}
