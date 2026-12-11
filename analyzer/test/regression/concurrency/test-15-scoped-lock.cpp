#include <mutex>
#include <pthread.h>
std::mutex mtx;
int shared = 0;
void* worker(void*) {
  std::scoped_lock<std::mutex> lk(mtx);
  shared = 42; // PROTECTED!
  return nullptr;
}
int main() {
  pthread_t t;
  pthread_create(&t, nullptr, worker, nullptr);
  pthread_join(t, nullptr);
  return shared;
}
