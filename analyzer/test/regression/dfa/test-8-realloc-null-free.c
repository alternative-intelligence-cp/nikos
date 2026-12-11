#include <stdlib.h>

int main(int argc, char** argv) {
  (void)argv;
  char* p = (char*)malloc(16);
  if (!p)
    return 0;
  char* q = (char*)realloc(p, (size_t)argc * 1024);
  if (!q) {
    free(p);
    return 1;
  }
  free(q);
  return 0;
}
