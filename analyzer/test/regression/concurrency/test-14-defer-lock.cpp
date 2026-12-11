#include <mutex>
#include <pthread.h>
std::mutex mtx;
int shared = 0;
void* worker(void*) {
  std::unique_lock<std::mutex> ul(mtx, std::defer_lock); // NOT locked!
  shared = 42; // DATA RACE!
  return nullptr;
}
int main() {
  pthread_t t;
  pthread_create(&t, nullptr, worker, nullptr);
  shared = 1;
  pthread_join(t, nullptr);
  return shared;
}
