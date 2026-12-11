#include <mutex>
std::mutex m1, m2;
int shared = 0;
int main() {
  m1.lock();
  m2.lock();
  std::scoped_lock<std::mutex, std::mutex> lk(std::adopt_lock, m1, m2);
  shared = 1;
  return 0;
}
