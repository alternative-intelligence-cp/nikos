#include <mutex>
#include <pthread.h>
#include <shared_mutex>

std::shared_mutex sm;
int config = 0;
int counter = 0;

void* worker(void*) {
  std::unique_lock< std::shared_mutex > w(sm);
  counter++;
  return nullptr;
}

// The thread is created by a helper function, so the number of threads known
// to be running in main stays 0: main's writes are checked only because main
// uses mutexes.
__attribute__((noinline)) pthread_t spawn() {
  pthread_t t;
  pthread_create(&t, nullptr, worker, nullptr);
  return t;
}

int main() {
  pthread_t t = spawn();
  int c;
  {
    std::shared_lock< std::shared_mutex > r(sm, std::defer_lock);
    std::lock_guard< std::shared_lock< std::shared_mutex > > g(r);
    c = config;
  }
  counter += c;
  pthread_join(t, nullptr);
  return 0;
}
