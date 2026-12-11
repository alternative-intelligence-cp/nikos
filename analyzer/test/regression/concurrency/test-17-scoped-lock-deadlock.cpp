#include <mutex>
std::mutex m1, m2;
int shared = 0;
int main() {
  m2.lock();
  std::scoped_lock<std::mutex, std::mutex> lk(m1, m2); // DEADLOCK on m2!
  shared = 1;
  return 0;
}
