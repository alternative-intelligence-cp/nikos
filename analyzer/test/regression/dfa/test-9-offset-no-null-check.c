// free() at a provably non-zero offset is an error even when the
// pointer may be null (freeing null shifted by 1 frees address 1):
// upstream IKOS #344 without the null check of test-6.
#include <stdlib.h>

int main(void) {
  char* p = (char*)malloc(1);
  free(p + 1);
  return 0;
}
