// An uninitialized local is masked with a constant: this is reported as a
// warning and the analysis goes on. The write that follows is out of bounds.
int a[10];

int main(int argc, char** argv) {
  int x;
  int y = x & 1;    // line 7: uninitialized
  a[argc + 11] = 1; // line 8: out of bounds
  return y ? 2 : 3;
}
