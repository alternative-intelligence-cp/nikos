#include <mutex>
#include <chrono>
#include <pthread.h>

std::timed_mutex m;
int shared = 0;

void* worker(void*) {
  // try_lock_for: may time out WITHOUT acquiring m. The write below is
  // unprotected whenever the try fails, so a race warning is expected.
  std::unique_lock<std::timed_mutex> lk(m, std::chrono::milliseconds(1));
  shared = 1;
  return nullptr;
}

int main() {
  pthread_t t;
  pthread_create(&t, nullptr, worker, nullptr);
  {
    std::lock_guard<std::timed_mutex> g(m);
    shared = 2;
  }
  pthread_join(t, nullptr);
  return shared;
}
