#include <thread>

struct Worker {
  int denom;
  int* ptr;
  void operator()() const {}
};

int main() {
  int x = 1;
  Worker w{0, &x};
  std::thread t(w);
  t.join();
  int v = *w.ptr;
  return v / w.denom;
}
