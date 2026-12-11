#include <pthread.h>

int shared[8];

void* worker(void* arg) {
  long idx;
  shared[idx] = 1;
  return arg;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, NULL, worker, NULL);
  shared[0] = 2;
  pthread_join(t, NULL);
  return 0;
}
