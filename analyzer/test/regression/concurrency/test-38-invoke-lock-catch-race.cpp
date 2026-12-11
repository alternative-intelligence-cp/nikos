#include <mutex>
#include <pthread.h>

std::mutex m;
int shared = 0;

void* worker(void*) {
  try {
    std::lock_guard<std::mutex> g(m);
    shared = 1; // protected when lock_guard succeeds
    return nullptr;
  } catch (...) {
  }
  shared = 2; // unprotected race when lock_guard throws without acquiring m
  return nullptr;
}

int main() {
  pthread_t t;
  pthread_create(&t, nullptr, worker, nullptr);
  {
    std::lock_guard<std::mutex> g(m);
    shared = 3;
  }
  pthread_join(t, nullptr);
  return 0;
}
