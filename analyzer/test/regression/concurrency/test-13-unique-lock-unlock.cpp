#include <mutex>
#include <pthread.h>
std::mutex mtx;
int shared = 0;
void* worker(void*) {
  std::unique_lock<std::mutex> ul(mtx);
  ul.unlock();
  shared = 42; // DATA RACE after unlock!
  return nullptr;
}
int main() {
  pthread_t t;
  pthread_create(&t, nullptr, worker, nullptr);
  pthread_join(t, nullptr);
  return shared;
}
