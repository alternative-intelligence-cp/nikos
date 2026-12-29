// memset with a non-constant value and a constant size used to abort
// with "unexpected literal for value" in ValueDomain::mem_set, which
// tested the size literal where the value literal was meant (upstream
// IKOS #340). The analysis must simply complete.
#include <string.h>

int main(int argc, char** argv) {
  char buf[16];
  memset(buf, argc, sizeof(buf)); // value is a variable, size a constant
  return buf[0];
}
