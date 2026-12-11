#include <stdlib.h>
extern void __ikos_assert(int);
int main(int argc, char **argv) {
  (void)argv;
  char *p = (char *)malloc(1);
  if (!p) return 0;
  char *q = (char *)realloc(p, (size_t)argc * 1024);
  if (!q) {
    __ikos_assert(0);
    free(p);
    return 1;
  }
  free(q);
  return 0;
}
