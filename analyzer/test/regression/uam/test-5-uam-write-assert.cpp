// test-5-uam-write-assert.cpp
//
// Use-after-move test: write through moved-from pointer, with the
// standard library assertions left enabled (libstdc++ enables them in
// unoptimized builds). std::unique_ptr::operator* then aborts on the
// null pointer before the write, so the write itself is unreachable:
// the checker reports a possible use after move (warning) instead of
// an error. On a standard library without such an assertion the same
// program is a definite use after move (error), as in test-4.
//
// Expected: error without library assertions, warning with them
#include <memory>

int main() {
    auto p = std::make_unique<int>(1);
    auto q = std::move(p);
    *p = 99;  // write-after-move: p.get() is null after move
    return *q;
}
