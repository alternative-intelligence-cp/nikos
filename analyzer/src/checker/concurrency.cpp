/*******************************************************************************
 *
 * \file
 * \brief Concurrency checker implementation
 *
 * Author: Alternative Intelligence (NIKOS)
 *
 * Contact: https://github.com/alternative-intelligence-cp/nikos
 *
 ******************************************************************************/

#include <algorithm>
#include <cstring>
#include <vector>

#include <ikos/analyzer/analysis/pointer/pointer.hpp>
#include <ikos/analyzer/checker/concurrency.hpp>
#include <ikos/analyzer/support/cast.hpp>
#include <ikos/analyzer/util/demangle.hpp>

namespace ikos {
namespace analyzer {

namespace {

/// \brief Maximum number of threads tracked, before giving up
const unsigned MaxThreadCount = 64;

/// \brief Return the function called by a call statement, or nullptr
///
/// Handles direct calls, and calls through a bitcast of a function pointer
/// constant within the same basic block.
ar::Function* called_function(ar::CallBase* call) {
  ar::Value* called = call->called();

  if (auto cst = dyn_cast< ar::FunctionPointerConstant >(called)) {
    return cst->function();
  }

  if (auto iv = dyn_cast< ar::InternalVariable >(called)) {
    ar::BasicBlock* bb = call->parent();
    for (auto it = bb->rbegin(), et = bb->rend(); it != et; ++it) {
      ar::Statement* s = *it;
      if (!s->has_result() || s->result() != iv) {
        continue;
      }
      if (auto unary = dyn_cast< ar::UnaryOperation >(s)) {
        if (unary->op() == ar::UnaryOperation::Bitcast) {
          if (auto cst =
                  dyn_cast< ar::FunctionPointerConstant >(unary->operand())) {
            return cst->function();
          }
        }
      }
      return nullptr;
    }
  }

  return nullptr;
}

/// \brief Return the function designated by the given value, or nullptr
ar::Function* function_of(ar::Value* value) {
  if (auto cst = dyn_cast< ar::FunctionPointerConstant >(value)) {
    return cst->function();
  }
  return nullptr;
}

/// \brief Return the position just after the ABI tags that start at `pos` in
/// the mangled name `name`, or `pos` if no ABI tag starts there
///
/// An ABI tag is 'B' followed by a source name, e.g. "B8ne200100". libc++
/// tags every function it marks _LIBCPP_HIDE_FROM_ABI, which includes the
/// constructors, destructors, lock() and unlock() of its lock guards, e.g.
/// _ZNSt3__111unique_lockINS_5mutexEE6unlockB8ne200100Ev. The tag comes right
/// after the name it applies to (the "C2", "D2" or "6unlock" above).
std::size_t skip_abi_tags(const std::string& name, std::size_t pos) {
  while (pos + 1 < name.size() && name[pos] == 'B' && name[pos + 1] >= '0' &&
         name[pos + 1] <= '9') {
    std::size_t p = pos + 1;
    std::size_t len = 0;
    while (p < name.size() && name[p] >= '0' && name[p] <= '9') {
      len = len * 10 + static_cast< std::size_t >(name[p] - '0');
      if (len > name.size()) {
        return pos;
      }
      ++p;
    }
    if (len == 0 || p + len > name.size()) {
      return pos;
    }
    pos = p + len;
  }
  return pos;
}

/// \brief Return the positions in `name` just after each occurrence of `head`
/// followed by optional ABI tags and then `tail`
std::vector< std::size_t > find_tagged(const std::string& name,
                                       const char* head,
                                       const char* tail) {
  std::vector< std::size_t > result;
  const std::size_t head_len = std::strlen(head);
  const std::size_t tail_len = std::strlen(tail);
  for (std::size_t pos = name.find(head); pos != std::string::npos;
       pos = name.find(head, pos + 1)) {
    std::size_t p = skip_abi_tags(name, pos + head_len);
    if (name.compare(p, tail_len, tail) == 0) {
      result.push_back(p + tail_len);
    }
  }
  return result;
}

/// \brief Return true if `head`, optional ABI tags and `tail` end `name`
bool ends_with_tagged(const std::string& name,
                      const char* head,
                      const char* tail) {
  for (std::size_t end : find_tagged(name, head, tail)) {
    if (end == name.size()) {
      return true;
    }
  }
  return false;
}

/// \brief Return true if the given mangled name is a constructor or a
/// destructor of std::lock_guard, std::unique_lock or std::scoped_lock
bool is_guard_method(const std::string& name, bool constructor) {
  for (const char* guard : {"_ZNSt10lock_guardI",
                            "_ZNSt11unique_lockI",
                            "_ZNSt11scoped_lockI",
                            "_ZNSt3__110lock_guardI",
                            "_ZNSt3__111unique_lockI",
                            "_ZNSt3__111scoped_lockI"}) {
    std::string prefix = guard;
    if (name.compare(0, prefix.size(), prefix) != 0) {
      continue;
    }
    // The template arguments end with 'E' (they may contain nested names,
    // e.g, "N2ns5MutexE"), then come the constructor "C1" or "C2", or the
    // destructor "D1" or "D2", possibly ABI tags (libc++), and the 'E'
    // closing the nested name (or 'I' for a constructor template).
    std::string suffix = name.substr(prefix.size());
    if (constructor) {
      for (const char* ctor : {"EC1", "EC2"}) {
        if (!find_tagged(suffix, ctor, "E").empty() ||
            !find_tagged(suffix, ctor, "I").empty()) {
          return true;
        }
      }
      return false;
    } else {
      return ends_with_tagged(suffix, "ED1", "Ev") ||
             ends_with_tagged(suffix, "ED2", "Ev");
    }
  }
  return false;
}

/// \brief Return true if the given guard constructor uses std::defer_lock_t or
/// std::try_to_lock_t (so it does not unconditionally acquire the mutex)
bool is_non_locking_guard_tag(const std::string& name) {
  return name.find("12defer_lock_t") != std::string::npos ||
         name.find("13try_to_lock_t") != std::string::npos;
}

/// \brief Return true if the given mangled name is std::unique_lock<...>::lock()
/// or unlock(), with or without ABI tags
bool is_unique_lock_method(const std::string& name, bool lock) {
  for (const char* p : {"_ZNSt11unique_lockI", "_ZNSt3__111unique_lockI"}) {
    std::string prefix = p;
    if (name.compare(0, prefix.size(), prefix) == 0 &&
        ends_with_tagged(name.substr(prefix.size()),
                         lock ? "E4lock" : "E6unlock",
                         "Ev")) {
      return true;
    }
  }
  return false;
}

/// \brief Return true if the given mangled name is std::unique_lock<...>'s
/// move constructor (is_assign == false) or move assignment operator
/// (is_assign == true), covering both libstdc++ and libc++ (std::__1, with or
/// without ABI tags) regardless of the Itanium ABI substitution index.
bool is_unique_lock_move(const std::string& name, bool is_assign) {
  for (const char* p : {"_ZNSt11unique_lockI", "_ZNSt3__111unique_lockI"}) {
    std::string prefix = p;
    if (name.compare(0, prefix.size(), prefix) != 0) {
      continue;
    }
    std::string suffix = name.substr(prefix.size());
    if (suffix.empty() || suffix.back() != '_') {
      continue;
    }
    std::vector< const char* > heads;
    if (is_assign) {
      heads = {"EaS"};
    } else {
      heads = {"EC1", "EC2"};
    }
    for (const char* head : heads) {
      for (std::size_t idx : find_tagged(suffix, head, "EOS")) {
        // The parameter is a substitution, "S_" or "S<seq-id>_"
        if (idx >= suffix.size()) {
          continue;
        }
        bool valid_sub = true;
        for (std::size_t i = idx; i + 1 < suffix.size(); ++i) {
          char c = suffix[i];
          if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z'))) {
            valid_sub = false;
            break;
          }
        }
        if (valid_sub) {
          return true;
        }
      }
    }
  }
  return false;
}

/// \brief Return true if `s[idx .. s.size() - 2]` consists only of valid
/// Itanium ABI substitution sequence characters `[0-9A-Z]` and `s` ends with
/// `'_'`
bool has_valid_sub_tail(const std::string& s, std::size_t idx) {
  if (s.empty() || s.back() != '_' || idx >= s.size()) {
    return false;
  }
  for (std::size_t i = idx; i + 1 < s.size(); ++i) {
    char c = s[i];
    if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z'))) {
      return false;
    }
  }
  return true;
}

/// \brief Return true if the given mangled name is
/// std::unique_lock<...>::swap(unique_lock&) or
/// std::swap(unique_lock<...>&, unique_lock<...>&), covering libstdc++ and
/// libc++ (with or without ABI tags)
bool is_unique_lock_swap(const std::string& name) {
  for (const char* p : {"_ZNSt11unique_lockI", "_ZNSt3__111unique_lockI"}) {
    std::string prefix = p;
    if (name.compare(0, prefix.size(), prefix) == 0) {
      std::string suffix = name.substr(prefix.size());
      for (std::size_t idx : find_tagged(suffix, "E4swap", "ERS")) {
        if (has_valid_sub_tail(suffix, idx)) {
          return true;
        }
      }
    }
  }
  struct FreeSwapPattern {
    const char* head;
    const char* mid;
  };
  for (const FreeSwapPattern& pat :
       {FreeSwapPattern{"_ZSt4swap", "EvRSt11unique_lockIT_ES"},
        FreeSwapPattern{"_ZNSt3__14swap", "EEvRNS_11unique_lockIT_EES"}}) {
    const std::size_t head_len = std::strlen(pat.head);
    if (name.compare(0, head_len, pat.head) != 0) {
      continue;
    }
    std::size_t tpos = skip_abi_tags(name, head_len);
    if (tpos >= name.size() || name[tpos] != 'I') {
      continue;
    }
    const std::size_t mid_len = std::strlen(pat.mid);
    for (std::size_t pos = name.find(pat.mid, tpos + 1);
         pos != std::string::npos;
         pos = name.find(pat.mid, pos + 1)) {
      if (has_valid_sub_tail(name, pos + mid_len)) {
        return true;
      }
    }
  }
  return false;
}

/// \brief Return true if `s` equals `head`, optional ABI tags, and `tail`
bool matches_tagged_exact(const std::string& s,
                          const char* head,
                          const char* tail) {
  const std::size_t head_len = std::strlen(head);
  const std::size_t tail_len = std::strlen(tail);
  if (s.compare(0, head_len, head) != 0) {
    return false;
  }
  std::size_t p = skip_abi_tags(s, head_len);
  return p + tail_len == s.size() && s.compare(p, tail_len, tail) == 0;
}

/// \brief Return true if `name` is exclusive `lock()` (`lock == true`) or
/// `unlock()` (`lock == false`) on a standard C++ mutex class (`std::mutex`,
/// `std::timed_mutex`, `std::shared_mutex`, `std::shared_timed_mutex`,
/// `std::recursive_mutex`, or `std::recursive_timed_mutex`), setting
/// `is_recursive` when the mutex type permits recursive locking
bool is_std_mutex_lock_or_unlock(const std::string& name,
                                 bool lock,
                                 bool& is_recursive) {
  struct MutexClass {
    const char* prefix;
    bool recursive;
  };
  const char* method = lock ? "4lock" : "6unlock";
  for (const MutexClass& cls :
       {MutexClass{"_ZNSt5mutex", false},
        MutexClass{"_ZNSt3__15mutex", false},
        MutexClass{"_ZNSt11timed_mutex", false},
        MutexClass{"_ZNSt3__111timed_mutex", false},
        MutexClass{"_ZNSt12shared_mutex", false},
        MutexClass{"_ZNSt3__112shared_mutex", false},
        MutexClass{"_ZNSt18shared_timed_mutex", false},
        MutexClass{"_ZNSt3__118shared_timed_mutex", false},
        MutexClass{"_ZNSt15recursive_mutex", true},
        MutexClass{"_ZNSt3__115recursive_mutex", true},
        MutexClass{"_ZNSt21recursive_timed_mutex", true},
        MutexClass{"_ZNSt3__121recursive_timed_mutex", true}}) {
    const std::size_t plen = std::strlen(cls.prefix);
    if (name.compare(0, plen, cls.prefix) == 0 &&
        matches_tagged_exact(name.substr(plen), method, "Ev")) {
      is_recursive = cls.recursive;
      return true;
    }
  }
  return false;
}

/// \brief Return true if the given mangled name is
/// std::unique_lock<...>::release(), with or without ABI tags
bool is_unique_lock_release(const std::string& name) {
  for (const char* p : {"_ZNSt11unique_lockI", "_ZNSt3__111unique_lockI"}) {
    std::string prefix = p;
    if (name.compare(0, prefix.size(), prefix) == 0 &&
        ends_with_tagged(name.substr(prefix.size()), "E7release", "Ev")) {
      return true;
    }
  }
  return false;
}

/// \brief Trim leading and trailing ASCII spaces
std::string trim_spaces(const std::string& s) {
  std::size_t start = 0;
  while (start < s.size() && s[start] == ' ') {
    ++start;
  }
  std::size_t end = s.size();
  while (end > start && s[end - 1] == ' ') {
    --end;
  }
  return s.substr(start, end - start);
}

/// \brief Return true if a demangled type string names `std::shared_lock<...>`
/// or a `std::unique_lock<...>` recursively wrapping one (in `std::` or an
/// inline namespace such as `std::__1::`)
bool is_demangled_shared_lock_type(std::string type, unsigned depth = 0) {
  if (depth > 8) {
    return false;
  }
  type = trim_spaces(type);
  for (const char* qual : {"const ", "volatile "}) {
    const std::size_t qlen = std::strlen(qual);
    while (type.compare(0, qlen, qual) == 0) {
      type = trim_spaces(type.substr(qlen));
    }
  }
  if (type.compare(0, 5, "std::") != 0) {
    return false;
  }
  std::size_t pos = 5;
  if (pos + 2 < type.size() && type[pos] == '_' && type[pos + 1] == '_') {
    std::size_t ns_end = type.find("::", pos);
    if (ns_end != std::string::npos) {
      pos = ns_end + 2;
    }
  }
  bool is_shared = false;
  if (type.compare(pos, 11, "shared_lock") == 0) {
    is_shared = true;
    pos += 11;
  } else if (type.compare(pos, 11, "unique_lock") == 0) {
    is_shared = false;
    pos += 11;
  } else {
    return false;
  }
  while (pos < type.size()) {
    if (type[pos] == ' ') {
      ++pos;
    } else if (type[pos] == '[') {
      int bdepth = 0;
      while (pos < type.size()) {
        if (type[pos] == '[') {
          ++bdepth;
        } else if (type[pos] == ']') {
          --bdepth;
          if (bdepth == 0) {
            ++pos;
            break;
          }
        }
        ++pos;
      }
    } else {
      break;
    }
  }
  if (pos >= type.size() || type[pos] != '<') {
    return false;
  }
  std::size_t open = pos;
  int angle_depth = 0;
  int paren_depth = 0;
  int bracket_depth = 0;
  std::size_t close = std::string::npos;
  for (std::size_t i = open; i < type.size(); ++i) {
    char c = type[i];
    if (c == '[') {
      ++bracket_depth;
    } else if (c == ']' && bracket_depth > 0) {
      --bracket_depth;
    } else if (bracket_depth == 0) {
      if (c == '(') {
        ++paren_depth;
      } else if (c == ')' && paren_depth > 0) {
        --paren_depth;
      } else if (paren_depth == 0) {
        if (c == '<') {
          ++angle_depth;
        } else if (c == '>') {
          --angle_depth;
          if (angle_depth == 0) {
            close = i;
            break;
          }
        }
      }
    }
  }
  if (close == std::string::npos) {
    return false;
  }
  std::string tail = trim_spaces(type.substr(close + 1));
  while (!tail.empty()) {
    if (tail.compare(0, 5, "const") == 0 &&
        (tail.size() == 5 || tail[5] == ' ')) {
      tail = trim_spaces(tail.substr(5));
    } else if (tail.compare(0, 8, "volatile") == 0 &&
               (tail.size() == 8 || tail[8] == ' ')) {
      tail = trim_spaces(tail.substr(8));
    } else {
      return false;
    }
  }
  if (is_shared) {
    return true;
  }
  std::string inner = trim_spaces(type.substr(open + 1, close - open - 1));
  return is_demangled_shared_lock_type(std::move(inner), depth + 1);
}

/// \brief Extract the top-level template argument strings of the outer guard
/// class or `std::swap<...>` from a demangled symbol name
bool extract_outer_template_args(const std::string& demangled,
                                 std::vector< std::string >& args) {
  args.clear();
  std::size_t open = std::string::npos;
  int paren_depth = 0;
  int bracket_depth = 0;
  for (std::size_t i = 0; i < demangled.size(); ++i) {
    char c = demangled[i];
    if (c == '[') {
      ++bracket_depth;
    } else if (c == ']' && bracket_depth > 0) {
      --bracket_depth;
    } else if (bracket_depth == 0) {
      if (c == '<') {
        open = i;
        break;
      } else if (c == '(') {
        return false;
      }
    }
  }
  if (open == std::string::npos) {
    return false;
  }
  int angle_depth = 0;
  paren_depth = 0;
  bracket_depth = 0;
  std::size_t arg_start = open + 1;
  for (std::size_t i = open; i < demangled.size(); ++i) {
    char c = demangled[i];
    if (c == '[') {
      ++bracket_depth;
    } else if (c == ']' && bracket_depth > 0) {
      --bracket_depth;
    } else if (bracket_depth == 0) {
      if (c == '(') {
        ++paren_depth;
      } else if (c == ')' && paren_depth > 0) {
        --paren_depth;
      } else if (paren_depth == 0) {
        if (c == '<') {
          ++angle_depth;
        } else if (c == '>') {
          --angle_depth;
          if (angle_depth == 0) {
            std::string piece =
                trim_spaces(demangled.substr(arg_start, i - arg_start));
            if (!piece.empty()) {
              args.push_back(std::move(piece));
            }
            return true;
          }
        } else if (c == ',' && angle_depth == 1) {
          args.push_back(
              trim_spaces(demangled.substr(arg_start, i - arg_start)));
          arg_start = i + 1;
        }
      }
    }
  }
  return false;
}

/// \brief Populate `is_shared_lock` with one entry per template argument of a
/// guard symbol `name`, indicating whether that argument is
/// `std::shared_lock<...>`. Returns true if decoded.
///
/// Returns false if the symbol cannot be demangled or parsed. There is no
/// partial decoding: a guard whose template arguments are not all known must
/// not be assumed to lock anything, see `guard_locks`.
bool guard_shared_lock_args(const std::string& name,
                            std::vector< bool >& is_shared_lock) {
  is_shared_lock.clear();
  std::string demangled = demangle(name);
  std::vector< std::string > targs;
  if (demangled == name || !extract_outer_template_args(demangled, targs)) {
    return false;
  }
  is_shared_lock.reserve(targs.size());
  for (const std::string& targ : targs) {
    is_shared_lock.push_back(is_demangled_shared_lock_type(targ));
  }
  return true;
}

/// \brief What the template arguments of a guard symbol say about its locks
enum class GuardLocks {
  /// At least one template argument is not `std::shared_lock<...>`: the guard
  /// acquires an exclusive lock
  Exclusive,
  /// Every template argument is `std::shared_lock<...>` (the guard acquires
  /// reader locks only), or the parameter pack is empty (`std::scoped_lock<>`)
  Reader,
  /// The template arguments cannot be decoded: it is unknown what the guard
  /// locks
  Unknown,
};

/// \brief Decode the template arguments of the guard symbol `name`, see
/// `guard_shared_lock_args`
///
/// Only the operations that add a mutex to the lockset ask this question (a
/// guard constructor and `lock()`), and they add one only for
/// `GuardLocks::Exclusive`. The operations that release a mutex or move a
/// guard binding (destructor, `unlock()`, `release()`, move and swap) never
/// ask: skipping one of them would leave a mutex in the lockset forever.
GuardLocks guard_locks(const std::string& name,
                       std::vector< bool >& is_shared_lock) {
  if (!guard_shared_lock_args(name, is_shared_lock)) {
    return GuardLocks::Unknown;
  }
  bool all_shared = std::all_of(is_shared_lock.begin(),
                                is_shared_lock.end(),
                                [](bool b) { return b; });
  return all_shared ? GuardLocks::Reader : GuardLocks::Exclusive;
}

} // end anonymous namespace

void ConcurrencyChecker::State::join_with(const State& other) {
  this->locks.join_with(other.locks); // intersection
  this->unknown_locks.join_with(other.unknown_locks); // intersection
  if (!this->threads || !other.threads) {
    this->threads = boost::none;
  } else {
    this->threads = std::max(*this->threads, *other.threads);
  }
  for (const auto& entry : other.guard_mutexes) {
    auto it = this->guard_mutexes.find(entry.first);
    if (it == this->guard_mutexes.end()) {
      this->guard_mutexes.emplace(entry.first, entry.second);
    } else {
      it->second.join_with(entry.second);
    }
  }
}

bool ConcurrencyChecker::State::equals(const State& other) const {
  if (!this->locks.equals(other.locks) ||
      !this->unknown_locks.equals(other.unknown_locks) ||
      this->threads != other.threads ||
      this->guard_mutexes.size() != other.guard_mutexes.size()) {
    return false;
  }
  for (auto it1 = this->guard_mutexes.begin(),
            it2 = other.guard_mutexes.begin(),
            et = this->guard_mutexes.end();
       it1 != et;
       ++it1, ++it2) {
    if (it1->first != it2->first || !it1->second.equals(it2->second)) {
      return false;
    }
  }
  return true;
}

ConcurrencyChecker::ConcurrencyChecker(Context& ctx) : Checker(ctx) {
  this->collect_functions();

  for (auto it = _ctx.bundle->function_begin(),
            et = _ctx.bundle->function_end();
       it != et;
       ++it) {
    ar::Function* fun = *it;
    if (fun->is_definition()) {
      this->analyze_function(fun);
    }
  }
}

CheckerName ConcurrencyChecker::name() const {
  return CheckerName::Concurrency;
}

const char* ConcurrencyChecker::description() const {
  return "Concurrency checker";
}

ConcurrencyChecker::Operation ConcurrencyChecker::classify(
    ar::CallBase* call,
    std::vector< ar::Value* >& mutexes,
    ar::Value*& guard,
    ar::Value*& src_guard,
    ar::Function*& start_routine) const {
  mutexes.clear();
  guard = nullptr;
  src_guard = nullptr;
  start_routine = nullptr;

  if (auto intrinsic = dyn_cast< ar::IntrinsicCall >(call)) {
    switch (intrinsic->intrinsic_id()) {
      case ar::Intrinsic::LibcPthreadMutexLock: {
        mutexes.push_back(call->argument(0));
        return Operation::Lock;
      }
      case ar::Intrinsic::LibcPthreadMutexUnlock: {
        mutexes.push_back(call->argument(0));
        return Operation::Unlock;
      }
      case ar::Intrinsic::LibcPthreadCreate: {
        // pthread_create(thread, attr, start_routine, arg)
        if (call->num_arguments() >= 3) {
          start_routine = function_of(call->argument(2));
        }
        return Operation::Create;
      }
      case ar::Intrinsic::LibcPthreadJoin: {
        return Operation::Join;
      }
      default: {
        return Operation::None;
      }
    }
  }

  ar::Function* fun = called_function(call);
  if (fun == nullptr || call->num_arguments() == 0) {
    return Operation::None;
  }
  const std::string& name = fun->name();

  bool is_recursive = false;
  if (is_std_mutex_lock_or_unlock(name, true, is_recursive)) {
    mutexes.push_back(call->argument(0));
    return is_recursive ? Operation::RecursiveLock : Operation::Lock;
  } else if (is_std_mutex_lock_or_unlock(name, false, is_recursive)) {
    mutexes.push_back(call->argument(0));
    return Operation::Unlock;
  } else if (is_guard_method(name, true)) {
    // Move constructor of std::unique_lock: transfer ownership from
    // argument(1) to argument(0). It only moves a guard binding, so it does
    // not depend on what the guard wraps.
    if (is_unique_lock_move(name, false)) {
      guard = call->argument(0);
      if (call->num_arguments() >= 2) {
        src_guard = call->argument(1);
      }
      return Operation::GuardMove;
    }
    std::vector< bool > is_shared;
    GuardLocks locks = guard_locks(name, is_shared);
    if (locks == GuardLocks::Reader) {
      // A guard wrapping only std::shared_lock (or an empty std::scoped_lock<>)
      // acquires only reader locks (or none) and must never enter the exclusive
      // lockset or suppress write race warnings. It is still a use of mutexes:
      // the function must stay in `_uses_mutexes`, otherwise its unprotected
      // writes are taken for sequential accesses when its thread count is 0
      // (e.g. a thread spawned by a helper function).
      // The constructed guard is bound to no mutex: `guard` is set so that
      // the binding an earlier guard left at its location is erased.
      guard = call->argument(0);
      return Operation::ReaderGuard;
    }
    // Constructor of std::lock_guard, std::unique_lock, or std::scoped_lock:
    // argument(0) is the guard `this`. Only std::scoped_lock takes multiple
    // mutex arguments; std::lock_guard and std::unique_lock take at most one
    // mutex at argument(1) (argument(2) may be a non-mutex pointer such as
    // const std::chrono::duration& or time_point&). Skip any std::shared_lock
    // arguments in a mixed std::scoped_lock so reader locks never enter the
    // exclusive lockset.
    guard = call->argument(0);
    if (name.find("11scoped_lockI") != std::string::npos) {
      std::vector< ar::Value* > ptr_args;
      for (unsigned i = 1; i < call->num_arguments(); ++i) {
        ar::Value* arg = call->argument(i);
        if (arg->type()->is_pointer()) {
          ptr_args.push_back(arg);
        }
      }
      std::size_t offset = (locks == GuardLocks::Exclusive &&
                            name.find("12adopt_lock_t") != std::string::npos &&
                            ptr_args.size() == is_shared.size() + 1)
                               ? 1
                               : 0;
      if (locks == GuardLocks::Exclusive &&
          ptr_args.size() == is_shared.size() + offset) {
        for (std::size_t idx = offset; idx < ptr_args.size(); ++idx) {
          if (!is_shared[idx - offset]) {
            mutexes.push_back(ptr_args[idx]);
          }
        }
      } else {
        // The pointer arguments do not match the template arguments one to
        // one, so it is unknown which of them are exclusive mutexes
        locks = GuardLocks::Unknown;
        mutexes = ptr_args;
      }
    } else if (call->num_arguments() >= 2 &&
               call->argument(1)->type()->is_pointer()) {
      mutexes.push_back(call->argument(1));
    }
    // A guard whose template arguments cannot be decoded may wrap a
    // std::shared_lock. It is bound to the objects it is given like any other
    // guard, so that its release is tracked, but what it holds is only
    // recorded for the deadlock check (`State::unknown_locks`): it never enters
    // the exclusive lockset.
    bool unknown = (locks == GuardLocks::Unknown);
    if (name.find("6chrono") != std::string::npos) {
      // Timed std::unique_lock constructors, taking a std::chrono duration
      // or time_point, only try to acquire the mutex for a bounded time
      // and may return without owning it: bind the guard to its mutex
      // without adding the mutex to the lockset.
      return Operation::GuardBind;
    }
    if (name.find("12adopt_lock_t") != std::string::npos) {
      return unknown ? Operation::GuardUnknownAdopt : Operation::GuardAdopt;
    }
    if (is_non_locking_guard_tag(name)) {
      return Operation::GuardBind;
    }
    return unknown ? Operation::GuardUnknownLock : Operation::GuardLock;
  } else if (is_guard_method(name, false) ||
             is_unique_lock_method(name, false)) {
    // Destructor of std::lock_guard/std::unique_lock or unique_lock::unlock():
    // argument(0) is the guard `this`. This never depends on what the guard
    // wraps: releasing a guard that is bound to no mutex changes nothing.
    guard = call->argument(0);
    return Operation::GuardUnlock;
  } else if (is_unique_lock_method(name, true)) {
    std::vector< bool > is_shared;
    switch (guard_locks(name, is_shared)) {
      case GuardLocks::Reader: {
        // std::unique_lock<std::shared_lock<...>>::lock() acquires a reader
        // lock
        return Operation::ReaderGuard;
      }
      case GuardLocks::Unknown: {
        // It is unknown what the guard acquires: what it is bound to is
        // recorded for the deadlock check only
        guard = call->argument(0);
        return Operation::GuardUnknownRelock;
      }
      case GuardLocks::Exclusive: {
      } break;
    }
    // std::unique_lock::lock(): argument(0) is the guard `this`.
    guard = call->argument(0);
    return Operation::GuardRelock;
  } else if (is_unique_lock_release(name)) {
    // std::unique_lock::release(): disassociate the guard without unlocking.
    guard = call->argument(0);
    return Operation::GuardRelease;
  } else if (is_unique_lock_move(name, true)) {
    // std::unique_lock::operator=(unique_lock&&): transfer ownership from
    // argument(1) to argument(0).
    guard = call->argument(0);
    if (call->num_arguments() >= 2) {
      src_guard = call->argument(1);
    }
    return Operation::GuardMoveAssign;
  } else if (is_unique_lock_swap(name)) {
    // std::unique_lock::swap(unique_lock&) or std::swap(unique_lock&, ...):
    // exchange ownership between argument(0) and argument(1).
    guard = call->argument(0);
    if (call->num_arguments() >= 2) {
      src_guard = call->argument(1);
    }
    return Operation::GuardSwap;
  } else if (name == "__ikos_pthread_create_wrapper") {
    // Inserted by ikos-pp for std::thread, see ModelStdThreadPass
    start_routine = function_of(call->argument(0));
    return Operation::Create;
  } else if (name == "_ZNSt6thread4joinEv" ||
             name == "_ZNSt3__16thread4joinEv") {
    return Operation::Join;
  }

  return Operation::None;
}

boost::optional< ConcurrencyChecker::PointsToSet > ConcurrencyChecker::
    points_to(ar::Value* pointer) const {
  if (auto gv = dyn_cast< ar::GlobalVariable >(pointer)) {
    return PointsToSet{_ctx.mem_factory->get_global(gv)};
  } else if (auto lv = dyn_cast< ar::LocalVariable >(pointer)) {
    return PointsToSet{_ctx.mem_factory->get_local(lv)};
  } else if (auto iv = dyn_cast< ar::InternalVariable >(pointer)) {
    if (_ctx.pointer == nullptr) {
      return boost::none;
    }
    PointsToSet pts = _ctx.pointer->results()
                          .get(_ctx.var_factory->get_internal(iv))
                          .points_to();
    if (pts.is_top() || pts.is_bottom()) {
      return boost::none;
    }
    return pts;
  } else {
    return boost::none;
  }
}

boost::optional< ConcurrencyChecker::PointsToSet > ConcurrencyChecker::
    known_targets(ar::Value* pointer, bool& complete) const {
  complete = true;
  if (auto pts = this->points_to(pointer)) {
    return pts;
  }
  complete = false;
  if (auto iv = dyn_cast< ar::InternalVariable >(pointer)) {
    if (_ctx.pointer == nullptr) {
      return boost::none;
    }
    // The pointer may hold an unknown value. The targets the pointer analysis
    // found for it are still targets it may have.
    PointsToSet pts = _ctx.pointer->results().known_targets(
        _ctx.var_factory->get_internal(iv));
    if (pts.is_top() || pts.is_bottom() || pts.is_empty()) {
      return boost::none;
    }
    return pts;
  }
  return boost::none;
}

boost::optional< ConcurrencyChecker::PointsToSet > ConcurrencyChecker::
    guard_mutexes(const State& state, ar::Value* guard) const {
  auto gpts = this->points_to(guard);
  if (!gpts) {
    return boost::none;
  }
  PointsToSet result = PointsToSet::bottom();
  for (MemoryLocation* gmem : *gpts) {
    auto it = state.guard_mutexes.find(gmem);
    if (it != state.guard_mutexes.end()) {
      result.join_with(it->second);
    }
  }
  if (result.is_bottom()) {
    return boost::none;
  }
  return result;
}

void ConcurrencyChecker::collect_functions() {
  for (auto it = _ctx.bundle->function_begin(),
            et = _ctx.bundle->function_end();
       it != et;
       ++it) {
    ar::Function* fun = *it;
    if (!fun->is_definition()) {
      continue;
    }

    for (ar::BasicBlock* bb : *fun->body()) {
      for (ar::Statement* stmt : *bb) {
        auto call = dyn_cast< ar::CallBase >(stmt);
        if (call == nullptr) {
          continue;
        }

        std::vector< ar::Value* > mutexes;
        ar::Value* guard = nullptr;
        ar::Value* src_guard = nullptr;
        ar::Function* start_routine = nullptr;
        Operation op =
            this->classify(call, mutexes, guard, src_guard, start_routine);

        if (op == Operation::Lock || op == Operation::RecursiveLock ||
            op == Operation::Unlock || op == Operation::GuardLock ||
            op == Operation::GuardAdopt || op == Operation::GuardBind ||
            op == Operation::GuardRelock || op == Operation::GuardUnlock ||
            op == Operation::GuardRelease || op == Operation::GuardMove ||
            op == Operation::GuardMoveAssign || op == Operation::GuardSwap ||
            op == Operation::ReaderGuard || op == Operation::GuardUnknownLock ||
            op == Operation::GuardUnknownAdopt ||
            op == Operation::GuardUnknownRelock) {
          this->_uses_mutexes.insert(fun);
        } else if (ar::Function* callee = called_function(call)) {
          // pthread_mutex_init, pthread_mutex_destroy, pthread_mutex_trylock...
          if (callee->name().compare(0, 14, "pthread_mutex_") == 0) {
            this->_uses_mutexes.insert(fun);
          }
        }
      }
    }
  }
}

void ConcurrencyChecker::analyze_function(ar::Function* fun) {
  ar::Code* body = fun->body();
  if (!body->has_entry_block()) {
    return;
  }

  // Initial state: no lock held; no thread running in main, an unknown number
  // of threads elsewhere (thread start routines and functions called from an
  // unknown context)
  State initial;
  initial.locks = Lockset::top();
  initial.threads = (fun->name() == "main") ? ThreadCount(0) : boost::none;

  boost::container::flat_map< ar::BasicBlock*, State > bb_in;
  std::vector< ar::BasicBlock* > worklist;
  boost::container::flat_set< ar::BasicBlock* > in_worklist;

  auto push = [&](ar::BasicBlock* bb) {
    if (in_worklist.insert(bb).second) {
      worklist.push_back(bb);
    }
  };

  bb_in.emplace(body->entry_block(), initial);
  push(body->entry_block());

  while (!worklist.empty()) {
    ar::BasicBlock* bb = worklist.back();
    worklist.pop_back();
    in_worklist.erase(bb);

    State current = bb_in.at(bb);
    ar::Invoke* end_invoke = nullptr;
    State invoke_exc_state;

    for (ar::Statement* stmt : *bb) {
      this->_states[stmt] = current;

      auto call = dyn_cast< ar::CallBase >(stmt);
      if (call == nullptr) {
        continue;
      }

      std::vector< ar::Value* > mutexes;
      ar::Value* guard = nullptr;
      ar::Value* src_guard = nullptr;
      ar::Function* start_routine = nullptr;
      Operation op =
          this->classify(call, mutexes, guard, src_guard, start_routine);
      if (auto invoke = dyn_cast< ar::Invoke >(call)) {
        if (op == Operation::Lock || op == Operation::RecursiveLock ||
            op == Operation::GuardLock || op == Operation::GuardAdopt ||
            op == Operation::GuardBind || op == Operation::GuardRelock ||
            op == Operation::GuardUnknownLock ||
            op == Operation::GuardUnknownAdopt ||
            op == Operation::GuardUnknownRelock || op == Operation::Join) {
          // On the exception edge of an invoke, a lock acquisition or guard
          // constructor threw before owning the mutex (and the guard's
          // destructor will not run on unwind), and a throwing thread::join()
          // did not join the thread: keep the pre-invoke state for
          // exception_dest().
          end_invoke = invoke;
          invoke_exc_state = current;
        }
      }
      // A released object leaves both locksets
      auto release = [&](MemoryLocation* mem) {
        current.locks.remove(mem);
        current.unknown_locks.remove(mem);
      };
      auto release_everything = [&]() {
        current.locks = Lockset::top();
        current.unknown_locks = Lockset::top();
      };
      auto release_all_guard_mutexes = [&]() {
        for (const auto& entry : current.guard_mutexes) {
          for (MemoryLocation* mem : entry.second) {
            release(mem);
          }
        }
      };
      auto release_mutexes = [&]() {
        // Release every possible mutex
        for (ar::Value* mutex : mutexes) {
          if (auto pts = this->points_to(mutex)) {
            for (MemoryLocation* mem : *pts) {
              release(mem);
            }
          } else {
            release_everything();
          }
        }
      };
      switch (op) {
        case Operation::Lock:
        case Operation::RecursiveLock: {
          // Only a mutex known precisely is definitely held
          for (ar::Value* mutex : mutexes) {
            auto pts = this->points_to(mutex);
            if (pts && pts->size() == 1) {
              current.locks.add(*pts->begin());
            }
          }
        } break;
        case Operation::Unlock: {
          release_mutexes();
        } break;
        case Operation::GuardLock:
        case Operation::GuardAdopt:
        case Operation::GuardBind:
        case Operation::GuardUnknownLock:
        case Operation::GuardUnknownAdopt: {
          // What an undecodable guard holds goes to `unknown_locks`
          bool unknown = (op == Operation::GuardUnknownLock ||
                          op == Operation::GuardUnknownAdopt);
          bool adopts = (op == Operation::GuardAdopt ||
                         op == Operation::GuardUnknownAdopt);
          auto gpts = this->points_to(guard);
          if (gpts && gpts->size() == 1) {
            current.guard_mutexes.erase(*gpts->begin());
          }
          for (ar::Value* mutex : mutexes) {
            auto mpts = this->points_to(mutex);
            if (mpts && gpts) {
              for (MemoryLocation* gmem : *gpts) {
                auto it = current.guard_mutexes.find(gmem);
                if (it == current.guard_mutexes.end()) {
                  current.guard_mutexes.emplace(gmem, *mpts);
                } else {
                  it->second.join_with(*mpts);
                }
              }
              if (op != Operation::GuardBind && mpts->size() == 1) {
                if (unknown) {
                  current.unknown_locks.add(*mpts->begin());
                } else {
                  current.locks.add(*mpts->begin());
                }
              }
              if (op == Operation::GuardUnknownAdopt) {
                // The adopted mutex leaves the exclusive lockset now. The
                // guard may be released where this function does not see it
                // (moved into a callee, or destroyed by one), and an
                // undecodable guard is never relied on to protect an access.
                // The mutex stays in `unknown_locks`: it is held.
                for (MemoryLocation* mem : *mpts) {
                  current.locks.remove(mem);
                }
              }
            } else if (adopts) {
              // Ownership of an already-locked mutex is adopted by an unknown
              // guard (or unknown mutex): drop it from the must-locksets since
              // its subsequent unlock/destruction cannot be tracked via a
              // guard binding.
              if (mpts) {
                for (MemoryLocation* mem : *mpts) {
                  release(mem);
                }
              } else {
                release_everything();
              }
            }
          }
        } break;
        case Operation::GuardMove:
        case Operation::GuardMoveAssign: {
          auto dpts = this->points_to(guard);
          auto spts =
              (src_guard != nullptr) ? this->points_to(src_guard) : boost::none;
          bool self_move = dpts && spts && dpts->size() == 1 &&
                           spts->size() == 1 &&
                           *dpts->begin() == *spts->begin();
          if (self_move) {
            break;
          }
          if (op == Operation::GuardMoveAssign) {
            // Move assignment releases any mutex currently owned by the target
            // guard before transferring ownership from the source guard.
            if (dpts) {
              if (auto dmpts = this->guard_mutexes(current, guard)) {
                for (MemoryLocation* mem : *dmpts) {
                  release(mem);
                }
              }
            } else {
              release_all_guard_mutexes();
            }
          }
          auto smpts = (src_guard != nullptr)
                           ? this->guard_mutexes(current, src_guard)
                           : boost::none;
          if (dpts) {
            if (dpts->size() == 1) {
              current.guard_mutexes.erase(*dpts->begin());
            }
            if (spts) {
              if (smpts) {
                for (MemoryLocation* dmem : *dpts) {
                  auto it = current.guard_mutexes.find(dmem);
                  if (it == current.guard_mutexes.end()) {
                    current.guard_mutexes.emplace(dmem, *smpts);
                  } else {
                    it->second.join_with(*smpts);
                  }
                }
              }
            } else {
              release_all_guard_mutexes();
            }
          } else if (spts) {
            if (smpts) {
              for (MemoryLocation* mem : *smpts) {
                release(mem);
              }
            }
          } else {
            release_all_guard_mutexes();
          }
          if (spts && spts->size() == 1) {
            current.guard_mutexes.erase(*spts->begin());
          }
        } break;
        case Operation::GuardSwap: {
          auto dpts = this->points_to(guard);
          auto spts =
              (src_guard != nullptr) ? this->points_to(src_guard) : boost::none;
          bool self_swap = dpts && spts && dpts->size() == 1 &&
                           spts->size() == 1 &&
                           *dpts->begin() == *spts->begin();
          if (self_swap) {
            break;
          }
          if (dpts && spts) {
            auto dmpts = this->guard_mutexes(current, guard);
            auto smpts = this->guard_mutexes(current, src_guard);
            if (dpts->size() == 1) {
              current.guard_mutexes.erase(*dpts->begin());
            }
            if (smpts) {
              for (MemoryLocation* dmem : *dpts) {
                auto it = current.guard_mutexes.find(dmem);
                if (it == current.guard_mutexes.end()) {
                  current.guard_mutexes.emplace(dmem, *smpts);
                } else {
                  it->second.join_with(*smpts);
                }
              }
            }
            if (spts->size() == 1) {
              current.guard_mutexes.erase(*spts->begin());
            }
            if (dmpts) {
              for (MemoryLocation* smem : *spts) {
                auto it = current.guard_mutexes.find(smem);
                if (it == current.guard_mutexes.end()) {
                  current.guard_mutexes.emplace(smem, *dmpts);
                } else {
                  it->second.join_with(*dmpts);
                }
              }
            }
          } else {
            release_all_guard_mutexes();
            if (dpts && dpts->size() == 1) {
              current.guard_mutexes.erase(*dpts->begin());
            }
            if (spts && spts->size() == 1) {
              current.guard_mutexes.erase(*spts->begin());
            }
          }
        } break;
        case Operation::GuardRelock:
        case Operation::GuardUnknownRelock: {
          if (auto mpts = this->guard_mutexes(current, guard)) {
            if (mpts->size() == 1) {
              if (op == Operation::GuardUnknownRelock) {
                current.unknown_locks.add(*mpts->begin());
              } else {
                current.locks.add(*mpts->begin());
              }
            }
          }
        } break;
        case Operation::GuardUnlock: {
          if (this->points_to(guard)) {
            if (auto mpts = this->guard_mutexes(current, guard)) {
              for (MemoryLocation* mem : *mpts) {
                release(mem);
              }
            }
          } else {
            release_all_guard_mutexes();
          }
        } break;
        case Operation::GuardRelease: {
          auto gpts = this->points_to(guard);
          if (gpts && gpts->size() == 1) {
            current.guard_mutexes.erase(*gpts->begin());
          }
        } break;
        case Operation::Create: {
          if (current.threads && *current.threads < MaxThreadCount) {
            current.threads = *current.threads + 1;
          } else {
            current.threads = boost::none;
          }
        } break;
        case Operation::Join: {
          if (current.threads && *current.threads > 0) {
            current.threads = *current.threads - 1;
          }
        } break;
        case Operation::ReaderGuard: {
          // Reader locks never enter the exclusive must-lockset. A constructed
          // reader guard (`guard` is set) is bound to no mutex: erase the
          // binding an earlier guard may have left at its location, as the
          // constructors of the other guards do.
          if (guard != nullptr) {
            auto gpts = this->points_to(guard);
            if (gpts && gpts->size() == 1) {
              current.guard_mutexes.erase(*gpts->begin());
            }
          }
        } break;
        case Operation::None: {
        } break;
      }
    }

    auto propagate = [&](ar::BasicBlock* succ, const State& state) {
      auto in_it = bb_in.find(succ);
      if (in_it == bb_in.end()) {
        bb_in.emplace(succ, state);
        push(succ);
      } else {
        State joined = in_it->second;
        joined.join_with(state);
        if (!joined.equals(in_it->second)) {
          in_it->second = joined;
          push(succ);
        }
      }
    };

    // Propagate to the successors
    if (end_invoke != nullptr) {
      propagate(end_invoke->normal_dest(), current);
      propagate(end_invoke->exception_dest(), invoke_exc_state);
    } else {
      for (auto it = bb->successor_begin(), et = bb->successor_end(); it != et;
           ++it) {
        propagate(*it, current);
      }
    }
  }
}

void ConcurrencyChecker::check(ar::Statement* stmt,
                               const value::AbstractDomain& inv,
                               CallContext* call_context) {
  if (inv.is_normal_flow_bottom()) {
    return; // Unreachable
  }

  if (auto load = dyn_cast< ar::Load >(stmt)) {
    this->check_memory_access(stmt, load->operand(), false, call_context);
  } else if (auto store = dyn_cast< ar::Store >(stmt)) {
    this->check_memory_access(stmt, store->pointer(), true, call_context);
  } else if (auto call = dyn_cast< ar::CallBase >(stmt)) {
    std::vector< ar::Value* > mutexes;
    ar::Value* guard = nullptr;
    ar::Value* src_guard = nullptr;
    ar::Function* start_routine = nullptr;
    Operation op =
        this->classify(call, mutexes, guard, src_guard, start_routine);
    if (op == Operation::Lock || op == Operation::GuardLock ||
        op == Operation::GuardUnknownLock) {
      // Locking an object that is already held is a deadlock whatever the
      // object is, so an undecodable guard is checked like any other
      for (ar::Value* mutex : mutexes) {
        bool complete = true;
        auto pts = this->known_targets(mutex, complete);
        this->check_lock(call, mutex, pts, complete, call_context);
      }
    } else if ((op == Operation::GuardRelock ||
                op == Operation::GuardUnknownRelock) &&
               guard != nullptr) {
      auto state_it = this->_states.find(call);
      boost::optional< PointsToSet > mpts =
          (state_it != this->_states.end())
              ? this->guard_mutexes(state_it->second, guard)
              : boost::none;
      this->check_lock(call, guard, mpts, /* complete = */ true, call_context);
    }
  }
}

void ConcurrencyChecker::check_memory_access(ar::Statement* stmt,
                                             ar::Value* pointer,
                                             bool is_write,
                                             CallContext* call_context) {
  auto state_it = this->_states.find(stmt);
  if (state_it == this->_states.end()) {
    return;
  }
  const State& state = state_it->second;

  // A subset of the targets is enough here: the access is checked for the
  // targets found, even if the pointer may also point to unknown memory
  bool complete = true;
  auto pts = this->known_targets(pointer, complete);
  if (!pts) {
    return; // Unknown memory access, reported by the buffer overflow checker
  }

  bool shared = std::any_of(pts->begin(), pts->end(), [](MemoryLocation* mem) {
    return isa< GlobalMemoryLocation >(mem) ||
           isa< DynAllocMemoryLocation >(mem);
  });
  if (!shared) {
    return;
  }

  // Threads may be running (or the function is called from an unknown
  // context), or the function uses mutexes and the access is a write
  ar::Function* fun = stmt->parent()->code()->function_or_null();
  bool concurrent = !state.threads || *state.threads > 0;
  bool suspicious = concurrent || (is_write && fun != nullptr &&
                                   this->_uses_mutexes.count(fun) != 0);

  Result result =
      (suspicious && state.locks.empty()) ? Result::Warning : Result::Ok;

  if (auto msg = this->display_check(result, stmt)) {
    *msg << "check_data_race(" << (is_write ? "write" : "read") << " through ";
    pointer->dump(msg->stream());
    if (result == Result::Ok) {
      *msg << "): protected or sequential access\n";
    } else {
      *msg << "): unprotected access to shared memory\n";
    }
  }

  this->_checks.insert(CheckKind::DataRace,
                       CheckerName::Concurrency,
                       result,
                       stmt,
                       call_context,
                       {pointer});
}

void ConcurrencyChecker::check_lock(ar::CallBase* call,
                                    ar::Value* mutex,
                                    const boost::optional< PointsToSet >& pts,
                                    bool complete,
                                    CallContext* call_context) {
  auto state_it = this->_states.find(call);
  if (state_it == this->_states.end() || state_it->second.locks.is_bottom()) {
    return;
  }
  // An object locked through an undecodable guard is held too
  const State& state = state_it->second;
  auto held = [&](MemoryLocation* mem) {
    return state.locks.contains(mem) || state.unknown_locks.contains(mem);
  };

  Result result = Result::Ok;
  if (pts) {
    bool all_held = std::all_of(pts->begin(),
                                pts->end(),
                                [&](MemoryLocation* mem) { return held(mem); });
    bool any_held = std::any_of(pts->begin(),
                                pts->end(),
                                [&](MemoryLocation* mem) { return held(mem); });
    if (all_held && complete) {
      result = Result::Error;
    } else if (any_held) {
      result = Result::Warning;
    }
  }

  if (auto msg = this->display_check(result, call)) {
    *msg << "check_deadlock(";
    mutex->dump(msg->stream());
    if (result == Result::Ok) {
      *msg << "): mutex is not held\n";
    } else if (result == Result::Warning) {
      *msg << "): mutex might be already held\n";
    } else {
      *msg << "): mutex is already held\n";
    }
  }

  this->_checks.insert(CheckKind::Deadlock,
                       CheckerName::Concurrency,
                       result,
                       call,
                       call_context,
                       {mutex});
}

} // end namespace analyzer
} // end namespace ikos
