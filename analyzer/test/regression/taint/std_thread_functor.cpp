#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

struct Worker {
  const char* fmt;
  void operator()() const {}
};

int main() {
  const char* env = std::getenv("FMT");
  if (!env)
    return 0;
  char buf[64];
  std::strncpy(buf, env, 63);
  buf[63] = '\0';
  Worker w{buf};
  std::thread t(w);
  t.join();
  std::printf(w.fmt);
  return 0;
}
