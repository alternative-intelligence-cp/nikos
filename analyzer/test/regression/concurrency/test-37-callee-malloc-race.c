// Regression test: with the concurrency checker on, the pointer analysis runs
// next to the interprocedural value analysis. Memory allocated in a called
// function (make) used to make the rest of main unreachable, so the race in
// main (line 29) was not reported.
#include <pthread.h>
#include <stdlib.h>

int shared = 0;

static int* make(void) {
  int* p = (int*)malloc(sizeof(int));
  if (p == NULL) {
    exit(1);
  }
  return p;
}

void* worker(void* arg) {
  shared = 1;
  return arg;
}

int main(void) {
  int* p = make();
  *p = 0;
  pthread_t t;
  if (pthread_create(&t, NULL, worker, NULL) != 0)
    return 1;
  shared = 2; // race with worker
  pthread_join(t, NULL);
  free(p);
  return 0;
}
