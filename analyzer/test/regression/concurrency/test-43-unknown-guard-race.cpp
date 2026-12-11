#include <mutex>
#include <new>
#include <pthread.h>

std::mutex m;
int shared = 0;

extern "C" void* get_guard_slot(void);

void* worker(void*) {
  void* slot = get_guard_slot();
  auto* gp = new (slot) std::lock_guard<std::mutex>(m);
  gp->~lock_guard();
  shared = 1; // unprotected: ~lock_guard() released m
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
  return 0;
}
