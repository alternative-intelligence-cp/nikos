#include <mutex>
std::mutex mtx;
int shared = 0;
int main() {
  mtx.lock();
  std::lock_guard<std::mutex> g(mtx); // DEADLOCK!
  shared = 1;
  mtx.unlock();
  return shared;
}
