#include <stdlib.h>

/* test-8-uaf-loop.c: free inside a loop, access after the loop.
   Every iteration allocates from the same allocation site, and the block of
   the second iteration is freed. The analysis summarizes the blocks of an
   allocation site, so the access after the loop is possibly a use-after-free.
   Expected: unsafe (warning at line 21). */

int main() {
  int* p = NULL;
  for (int i = 0; i < 3; i++) {
    p = (int*)malloc(sizeof(int));
    if (p == NULL) return 1;
    *p = i;
    if (i == 1) {
      free(p);  /* freed on iteration i==1 */
    }
  }
  /* p points to the block of the last iteration, which was not freed, but the
     analysis cannot distinguish it from the freed block. */
  return *p;
}
