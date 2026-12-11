// Regression test for memset with non-constant fill value and constant size
// (upstream IKOS #340/#342).
#include <string.h>

int main(int argc, char** argv) {
  (void)argv;
  char buf[16];
  memset(buf, argc, sizeof(buf));
  return buf[0];
}
