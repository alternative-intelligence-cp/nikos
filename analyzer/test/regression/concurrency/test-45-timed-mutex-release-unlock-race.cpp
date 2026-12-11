#include <mutex>
#include <pthread.h>

std::timed_mutex m;
int shared = 0;

void* worker(void*) {
  std::unique_lock<std::timed_mutex> lk(m);
  lk.release();
  m.unlock();
  shared = 1; // unprotected: timed_mutex::unlock() released m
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
  return 0;
}
