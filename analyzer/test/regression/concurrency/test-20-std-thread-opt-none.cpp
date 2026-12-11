// Regression test for the --opt=none pointer-analysis hang with std::thread.
// Purpose: assert that --opt=none terminates and matches --opt=basic.
// Note: the 'unsafe' verdict is libstdc++'s known false-positive warning inside
// bits/std_thread.h (access through 'this'), which is also emitted at --opt=basic.
#include <thread>

void f() {}

int main() {
  std::thread t(f);
  t.join();
  return 0;
}
