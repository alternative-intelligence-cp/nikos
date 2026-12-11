#include <mutex>
#include <utility>
#include <pthread.h>
std::mutex m, m2;
int s2 = 0;
void* worker(void*) {
  std::unique_lock<std::mutex> a;   // owns nothing
  std::unique_lock<std::mutex> b(m2);
  b = std::move(a);  // releases m2; b owns nothing
  s2 = 1;            // RACE: s2 is guarded by m2 elsewhere
  return nullptr;
}
int main() {
  pthread_t t;
  pthread_create(&t, nullptr, worker, nullptr);
  { std::lock_guard<std::mutex> g2(m2); s2 = 2; }
  pthread_join(t, nullptr);
  return s2;
}
