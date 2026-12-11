#include <mutex>
#include <pthread.h>

std::mutex m;
int shared = 0;

void* worker(void*) {
  std::unique_lock<std::mutex> a(m);
  std::unique_lock<std::mutex> b;
  std::swap(a, b);
  shared = 1; // protected: b now owns m
  b.unlock();
  shared = 2; // unprotected: b released m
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
