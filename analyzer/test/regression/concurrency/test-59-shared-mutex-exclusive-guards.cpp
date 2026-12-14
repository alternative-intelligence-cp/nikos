#include <mutex>
#include <pthread.h>
#include <shared_mutex>

std::shared_mutex sm;
int counter = 0;

void* worker(void*) {
  std::lock_guard< std::shared_mutex > g(sm);
  counter++;
  return nullptr;
}

int main() {
  pthread_t t;
  pthread_create(&t, nullptr, worker, nullptr);
  {
    std::unique_lock< std::shared_mutex > g(sm);
    counter++;
  }
  pthread_join(t, nullptr);
  return 0;
}
