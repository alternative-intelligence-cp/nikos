#include <mutex>
#include <utility>
#include <pthread.h>
std::mutex m, m2;
int s2 = 0;
void* worker(void*) {
  std::unique_lock<std::mutex> a;   // owns nothing
  std::unique_lock<std::mutex> b(m2);
  // twin: b still holds m2
  s2 = 1;
  return nullptr;
}
int main() {
  pthread_t t;
  pthread_create(&t, nullptr, worker, nullptr);
  { std::lock_guard<std::mutex> g2(m2); s2 = 2; }
  pthread_join(t, nullptr);
  return s2;
}
