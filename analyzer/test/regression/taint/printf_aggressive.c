#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
  char *fmt = getenv("FMT");
  if (!fmt) return 0;
  for (int i = 0; i < argc; i++) {
    printf(fmt);
  }
  return 0;
}
