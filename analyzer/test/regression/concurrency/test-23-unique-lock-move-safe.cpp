#include <mutex>
#include <utility>
#include <pthread.h>

std::mutex m;
int shared = 0;

void* worker(void*) {
  std::unique_lock<std::mutex> a(m);
  std::unique_lock<std::mutex> b(std::move(a));
  b.unlock();
  b.lock();
  shared = 1; // protected: b re-acquired m
  b.unlock();
  return nullptr;
}

int main() {
  pthread_t t;
  pthread_create(&t, nullptr, worker, nullptr);
  {
    std::lock_guard<std::mutex> g(m);
    shared = 2;
  }
  pthread_join(t, nullptr);
  return shared;
}
