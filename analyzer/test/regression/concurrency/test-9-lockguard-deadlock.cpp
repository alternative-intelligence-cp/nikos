#include <mutex>
std::mutex mtx;
int shared = 0;
int main() {
  std::lock_guard<std::mutex> g1(mtx);
  std::lock_guard<std::mutex> g2(mtx); // DEADLOCK on same mtx!
  shared = 1;
  return shared;
}
