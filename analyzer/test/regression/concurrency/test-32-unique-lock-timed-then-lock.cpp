#include <mutex>
#include <chrono>
#include <pthread.h>

std::timed_mutex m;
int shared = 0;

void* worker(void*) {
  // The timed constructor may fail to acquire m, but the explicit lock()
  // below acquires it unconditionally.
  std::unique_lock<std::timed_mutex> lk(m, std::chrono::milliseconds(1));
  lk.lock();
  shared = 1;  // protected by m through lk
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
