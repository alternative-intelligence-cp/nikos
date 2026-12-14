#include <mutex>
#include <pthread.h>
#include <shared_mutex>

std::mutex m;
std::shared_mutex sm;
int a = 0;
int b = 0;

void* worker(void*) {
  std::lock_guard< std::mutex > g(m);
  a++;
  b++;
  return nullptr;
}

int main() {
  pthread_t t;
  pthread_create(&t, nullptr, worker, nullptr);
  {
    std::shared_lock< std::shared_mutex > r(sm, std::defer_lock);
    std::scoped_lock< std::mutex, std::shared_lock< std::shared_mutex > > g(m, r);
    a++;
  }
  a++;
  {
    std::shared_lock< std::shared_mutex > r(sm, std::defer_lock);
    std::scoped_lock< std::shared_lock< std::shared_mutex >, std::mutex > g(r, m);
    b++;
  }
  b++;
  pthread_join(t, nullptr);
  return 0;
}
