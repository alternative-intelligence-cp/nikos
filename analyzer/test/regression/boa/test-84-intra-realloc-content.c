#include <stdlib.h>

int tab[10];
int a;

// A pointer stored in a block is still there after realloc()
int main(void) {
  int** v = (int**)malloc(sizeof(int*));
  if (!v) {
    return 1;
  }
  v[0] = &a;
  v = (int**)realloc(v, 4 * sizeof(int*));
  if (!v) {
    return 1;
  }
  int* p = v[0];
  *p = 3;
  tab[12] = 1; // out of bounds
  return 0;
}
