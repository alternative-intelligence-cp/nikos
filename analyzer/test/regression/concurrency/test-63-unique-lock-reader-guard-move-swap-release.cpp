#include <mutex>
#include <pthread.h>
#include <shared_mutex>
#include <utility>

std::shared_mutex sm;
std::mutex m;
int counter = 0;
int total = 0;

typedef std::unique_lock< std::shared_lock< std::shared_mutex > > ReaderGuard;

void* worker(void*) {
  std::shared_lock< std::shared_mutex > r(sm);
  counter++;
  return nullptr;
}

// Control: the same operations on reader guards under a std::mutex neither
// release it nor hide it.
void* control(void*) {
  std::lock_guard< std::mutex > x(m);
  std::shared_lock< std::shared_mutex > r1(sm, std::defer_lock);
  std::shared_lock< std::shared_mutex > r2(sm, std::defer_lock);
  ReaderGuard a(r1);
  ReaderGuard b(std::move(a));
  ReaderGuard c;
  c = std::move(b);
  ReaderGuard d(r2, std::defer_lock);
  c.swap(d);
  d.release();
  total++;
  r1.unlock();
  return nullptr;
}

// Both threads write `counter` holding only reader locks on `sm`: a data race.
// Moving, swapping and releasing the reader guard never makes it an exclusive
// lock.
int main() {
  pthread_t t;
  pthread_create(&t, nullptr, worker, nullptr);
  std::shared_lock< std::shared_mutex > r1(sm, std::defer_lock);
  std::shared_lock< std::shared_mutex > r2(sm, std::defer_lock);
  ReaderGuard a(r1);
  ReaderGuard b(std::move(a));
  counter++;
  ReaderGuard c;
  c = std::move(b);
  counter++;
  ReaderGuard d(r2, std::defer_lock);
  c.swap(d);
  counter++;
  d.release();
  counter++;
  r1.unlock();
  pthread_join(t, nullptr);
  return 0;
}
