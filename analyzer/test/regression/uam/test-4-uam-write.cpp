// test-4-uam-write.cpp
//
// Use-after-move test: write through moved-from pointer.
// This is a write operation through the moved-from ptr, which is
// also a use-after-move (stores to the memory p points at after p is emptied).
//
// The libstdc++ assertions are disabled so that std::unique_ptr::operator*
// does not abort on the null pointer before the write (see test-5 for the
// assertions-enabled variant).
//
// Expected: error (use after move — write through moved-from pointer)
#define _GLIBCXX_NO_ASSERTIONS 1
#include <memory>

int main() {
    auto p = std::make_unique<int>(1);
    auto q = std::move(p);
    *p = 99;  // write-after-move: p.get() is null after move
    return *q;
}
