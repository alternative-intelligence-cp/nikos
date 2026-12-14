// A bit-field is read from a structure that was never written: the storage
// unit is uninitialized when it is masked.
struct S {
  unsigned a : 3;
  unsigned b : 5;
};

int main(void) {
  struct S s;
  return s.a ? 2 : 3; // line 10: uninitialized
}
