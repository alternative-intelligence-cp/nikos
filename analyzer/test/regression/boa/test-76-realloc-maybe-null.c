#include <stdlib.h>

int main(int argc, char** argv) {
  (void)argv;
  int* p = NULL;
  if (argc > 1) {
    p = (int*)malloc(2 * sizeof(int));
    if (!p)
      return 1;
    p[0] = 1;
    p[1] = 1;
  }
  int* q = (int*)realloc(p, 4 * sizeof(int));
  if (!q)
    return 1;
  int r = 100 / q[0];
  int a[4];
  a[argc + 3] = r;
  return r;
}
