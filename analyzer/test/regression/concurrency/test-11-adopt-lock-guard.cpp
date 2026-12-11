#include <mutex>
std::mutex m;
int shared = 0;
int main() {
  m.lock();
  std::lock_guard<std::mutex> g(m, std::adopt_lock);
  shared = 1;
  return 0;
}
