#include <stdlib.h>

int main(int argc, char** argv) {
  (void)argv;
  int* p = (int*)malloc(4 * sizeof(int));
  if (!p)
    return 1;
  p[0] = 1;
  for (int i = 1; i < argc; i++) {
    int* q = (int*)realloc(p, 8 * sizeof(int));
    if (!q) {
      free(p);
      return 1;
    }
    p = q;
    int r = 100 / p[0];
    int a[4];
    a[i + 3] = r;
  }
  free(p);
  return 0;
}
