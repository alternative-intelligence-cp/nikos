// malloc with a constant size can still return NULL: the assertion
// under the null check must be reachable (upstream IKOS #330).
#include <stdlib.h>

extern void __ikos_assert(int);

int main(void) {
  char* p = (char*)malloc(1);
  if (!p) {
    __ikos_assert(0);
  }
  free(p);
  return 0;
}
