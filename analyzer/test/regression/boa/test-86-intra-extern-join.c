extern char* small(void);
extern int cond(void);

char buf[10];

// `p` is either the result of a function that is not in the bundle, or `buf`.
// The pointer analysis only knows `buf`: this shall not be used to prove the
// second access.
int main(void) {
  char* p = cond() ? small() : buf;
  p[0] = 1;
  p[5] = 1;
  return 0;
}
