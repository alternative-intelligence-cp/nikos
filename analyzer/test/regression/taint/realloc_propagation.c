#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char** argv) {
  (void)argv;
  char* p = (char*)malloc(64);
  if (!p)
    return 0;
  char* env = getenv("FMT");
  if (!env) {
    free(p);
    return 0;
  }
  strncpy(p, env, 63);
  p[63] = '\0';
  char* q = (char*)realloc(p, (size_t)argc * 1024);
  if (!q) {
    printf(p);
    free(p);
    return 1;
  }
  printf(q);
  free(q);
  return 0;
}
