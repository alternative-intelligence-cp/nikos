#include <mutex>
#include <utility>
#include <pthread.h>

std::mutex m;
int shared = 0;

void* worker(void*) {
  std::unique_lock<std::mutex> b;
  {
    std::unique_lock<std::mutex> a(m);
    b = std::move(a);
  } // a is destroyed here; b still owns m
  shared = 1; // protected: a's destructor must not release m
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
