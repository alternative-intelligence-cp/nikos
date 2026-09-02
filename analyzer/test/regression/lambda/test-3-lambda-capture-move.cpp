// test-3-lambda-capture-move.cpp
//
// Lambda test: capture a unique_ptr by move into the closure.
// The ownership is transferred into the closure; the original 'p' is
// moved-from (empty) but is never accessed after the capture, so there
// is no use-after-move bug.
//
// Expected: safe
#include <memory>

int make_and_call() {
  auto p = std::make_unique< int >(99);
  // Capture p by move: p is moved into the closure object. After this, p is
  // moved-from (p.get() == nullptr), but p is not used again.
  auto f = [q = std::move(p)]() { return *q; };
  return f();
}

int main() {
  return make_and_call() - 99; // returns 0
}
