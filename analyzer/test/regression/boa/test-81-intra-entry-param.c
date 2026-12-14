int tab[10];

// The parameters of an entry point come from code that is not in the bundle
int main(int argc, char** argv) {
  char* s = argv[1];
  if (s) {
    tab[0] = s[0];
  }
  tab[12] = 1; // out of bounds
  return 0;
}
