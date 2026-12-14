#include <mutex>
#include <pthread.h>
#include <shared_mutex>

std::shared_mutex sm;
int counter = 0;

void* worker(void*) {
  std::shared_lock< std::shared_mutex > r(sm, std::defer_lock);
  std::unique_lock< std::shared_lock< std::shared_mutex > > g(r);
  counter++;
  return nullptr;
}

int main() {
  pthread_t t;
  pthread_create(&t, nullptr, worker, nullptr);
  {
    std::shared_lock< std::shared_mutex > r(sm, std::defer_lock);
    std::unique_lock< std::shared_lock< std::shared_mutex > > g(r, std::defer_lock);
    g.lock();
    counter++;
    g.unlock();
    counter++;
  }
  pthread_join(t, nullptr);
  return 0;
}
