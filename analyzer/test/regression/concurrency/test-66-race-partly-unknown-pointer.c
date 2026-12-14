/* test-66-race-partly-unknown-pointer.c
 * The pointer written through is the address of a global or what an external
 * function returns: the pointer analysis knows one of its targets only.
 * Expected: data race warning on the write (unsafe).
 */
#include <pthread.h>

extern int* elsewhere(void);

int g_counter = 0; /* shared global */

void* worker(void* arg) {
  g_counter++;
  return NULL;
}

int main(int argc, char** argv) {
  pthread_t t;
  pthread_create(&t, NULL, worker, NULL);
  int* p = (argc > 1) ? elsewhere() : &g_counter;
  *p = 1; /* line 21: unprotected write */
  pthread_join(t, NULL);
  return 0;
}
