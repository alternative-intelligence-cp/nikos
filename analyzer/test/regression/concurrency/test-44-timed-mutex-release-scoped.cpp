#include <mutex>
#include <pthread.h>

std::timed_mutex m;
int shared = 0;

void* worker(void*) {
  {
    std::unique_lock<std::timed_mutex> lk(m);
    lk.release();
  }
  shared = 1; // protected: release() disassociated lk without unlocking m
  m.unlock();
  shared = 2; // unprotected: timed_mutex::unlock() released m
  return nullptr;
}

int main() {
  pthread_t t;
  pthread_create(&t, nullptr, worker, nullptr);
  m.lock();
  shared = 3; // protected by timed_mutex::lock()
  m.unlock();
  pthread_join(t, nullptr);
  return 0;
}
