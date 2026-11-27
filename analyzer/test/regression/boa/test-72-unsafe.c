// Upstream IKOS issue #294: the address of a local passed to an unknown
// external function (here scanf) must make the local's value unknown.
#include <stddef.h>
#include <stdio.h>

int a[10];

int main(void) {
  size_t l = 5;
  if (scanf("%zu", &l) != 1) {
    return 1;
  }
  for (size_t i = 0; i < l; i++) {
    a[i] = (int)i;
  }
  return 0;
}
