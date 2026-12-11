#include <stdlib.h>

int main(int argc, char** argv) {
  (void)argv;
  // Freeing an inttoptr pointer is an invalid free (the pointer was never
  // heap-allocated), not a free at a non-zero offset from a base allocation.
  void* p = (void*)(long)argc;
  free(p);
  return 0;
}
