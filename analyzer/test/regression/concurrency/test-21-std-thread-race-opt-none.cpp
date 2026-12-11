#include <thread>

int shared = 0;

void worker() {
  shared = 2;
}

int main() {
  std::thread t(worker);
  shared = 1;
  t.join();
  return shared;
}
