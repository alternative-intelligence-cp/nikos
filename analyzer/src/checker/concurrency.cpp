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

/// \brief Return true if the given mangled name is a constructor or a
/// destructor of std::lock_guard or std::unique_lock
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
    // destructor "D1" or "D2", and the 'E' closing the nested name.
    std::string suffix = name.substr(prefix.size());
    if (constructor) {
      return suffix.find("EC1E") != std::string::npos ||
             suffix.find("EC2E") != std::string::npos ||
             suffix.find("EC1I") != std::string::npos ||
             suffix.find("EC2I") != std::string::npos;
    } else {
      for (const char* dtor : {"ED1Ev", "ED2Ev"}) {
        std::string s = dtor;
        if (suffix.size() >= s.size() &&
            suffix.compare(suffix.size() - s.size(), s.size(), s) == 0) {
          return true;
        }
      }
      return false;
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
/// or unlock()
bool is_unique_lock_method(const std::string& name, bool lock) {
  const std::string suffix = lock ? "E4lockEv" : "E6unlockEv";
  for (const char* p : {"_ZNSt11unique_lockI", "_ZNSt3__111unique_lockI"}) {
    std::string prefix = p;
    if (name.compare(0, prefix.size(), prefix) == 0 &&
        name.size() >= prefix.size() + suffix.size() &&
        name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0) {
      return true;
    }
  }
  return false;
}

/// \brief Return true if the given mangled name is std::unique_lock<...>'s
/// move constructor (is_assign == false) or move assignment operator
/// (is_assign == true), covering both libstdc++ and libc++ (std::__1)
/// regardless of the Itanium ABI substitution index.
bool is_unique_lock_move(const std::string& name, bool is_assign) {
  for (const char* p : {"_ZNSt11unique_lockI", "_ZNSt3__111unique_lockI"}) {
    std::string prefix = p;
    if (name.compare(0, prefix.size(), prefix) != 0) {
      continue;
    }
    std::string suffix = name.substr(prefix.size());
    const char* markers[2] = {is_assign ? "EaSEOS" : "EC1EOS",
                              is_assign ? "EaSEOS" : "EC2EOS"};
    for (const char* marker : markers) {
      std::size_t pos = suffix.rfind(marker);
      if (pos == std::string::npos) {
        continue;
      }
      std::size_t idx = pos + std::strlen(marker);
      if (idx < suffix.size() && suffix.back() == '_') {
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

} // end anonymous namespace

void ConcurrencyChecker::State::join_with(const State& other) {
  this->locks.join_with(other.locks); // intersection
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
  if (!this->locks.equals(other.locks) || this->threads != other.threads ||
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

  if (name == "_ZNSt5mutex4lockEv" || name == "_ZNSt3__15mutex4lockEv") {
    mutexes.push_back(call->argument(0));
    return Operation::Lock;
  } else if (name == "_ZNSt5mutex6unlockEv" ||
             name == "_ZNSt3__15mutex6unlockEv") {
    mutexes.push_back(call->argument(0));
    return Operation::Unlock;
  } else if (is_guard_method(name, true)) {
    // Move constructor of std::unique_lock: transfer ownership from
    // argument(1) to argument(0).
    if (is_unique_lock_move(name, false)) {
      guard = call->argument(0);
      if (call->num_arguments() >= 2) {
        src_guard = call->argument(1);
      }
      return Operation::GuardMove;
    }
    // Constructor of std::lock_guard, std::unique_lock, or std::scoped_lock:
    // argument(0) is the guard `this`. Only std::scoped_lock takes multiple
    // mutex arguments; std::lock_guard and std::unique_lock take at most one
    // mutex at argument(1) (argument(2) may be a non-mutex pointer such as
    // const std::chrono::duration& or time_point&).
    guard = call->argument(0);
    if (name.find("11scoped_lockI") != std::string::npos) {
      for (unsigned i = 1; i < call->num_arguments(); ++i) {
        ar::Value* arg = call->argument(i);
        if (arg->type()->is_pointer()) {
          mutexes.push_back(arg);
        }
      }
    } else if (call->num_arguments() >= 2 &&
               call->argument(1)->type()->is_pointer()) {
      mutexes.push_back(call->argument(1));
    }
    if (name.find("6chrono") != std::string::npos) {
      // Timed std::unique_lock constructors, taking a std::chrono duration
      // or time_point, only try to acquire the mutex for a bounded time
      // and may return without owning it: bind the guard to its mutex
      // without adding the mutex to the lockset.
      return Operation::GuardBind;
    }
    if (name.find("12adopt_lock_t") != std::string::npos) {
      return Operation::GuardAdopt;
    }
    if (is_non_locking_guard_tag(name)) {
      return Operation::GuardBind;
    }
    return Operation::GuardLock;
  } else if (is_guard_method(name, false) ||
             is_unique_lock_method(name, false)) {
    // Destructor of std::lock_guard/std::unique_lock or unique_lock::unlock():
    // argument(0) is the guard `this`.
    guard = call->argument(0);
    return Operation::GuardUnlock;
  } else if (is_unique_lock_method(name, true)) {
    // std::unique_lock::lock(): argument(0) is the guard `this`.
    guard = call->argument(0);
    return Operation::GuardRelock;
  } else if (is_unique_lock_move(name, true)) {
    // std::unique_lock::operator=(unique_lock&&): transfer ownership from
    // argument(1) to argument(0).
    guard = call->argument(0);
    if (call->num_arguments() >= 2) {
      src_guard = call->argument(1);
    }
    return Operation::GuardMoveAssign;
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

        if (op == Operation::Lock || op == Operation::Unlock ||
            op == Operation::GuardLock || op == Operation::GuardAdopt ||
            op == Operation::GuardBind || op == Operation::GuardRelock ||
            op == Operation::GuardUnlock || op == Operation::GuardMove ||
            op == Operation::GuardMoveAssign) {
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
      switch (op) {
        case Operation::Lock: {
          // Only a mutex known precisely is definitely held
          for (ar::Value* mutex : mutexes) {
            auto pts = this->points_to(mutex);
            if (pts && pts->size() == 1) {
              current.locks.add(*pts->begin());
            }
          }
        } break;
        case Operation::Unlock: {
          // Release every possible mutex
          for (ar::Value* mutex : mutexes) {
            if (auto pts = this->points_to(mutex)) {
              for (MemoryLocation* mem : *pts) {
                current.locks.remove(mem);
              }
            }
          }
        } break;
        case Operation::GuardLock:
        case Operation::GuardAdopt:
        case Operation::GuardBind: {
          if (auto gpts = this->points_to(guard)) {
            if (gpts->size() == 1) {
              current.guard_mutexes.erase(*gpts->begin());
            }
          }
          for (ar::Value* mutex : mutexes) {
            auto mpts = this->points_to(mutex);
            if (mpts) {
              if (auto gpts = this->points_to(guard)) {
                for (MemoryLocation* gmem : *gpts) {
                  auto it = current.guard_mutexes.find(gmem);
                  if (it == current.guard_mutexes.end()) {
                    current.guard_mutexes.emplace(gmem, *mpts);
                  } else {
                    it->second.join_with(*mpts);
                  }
                }
              }
              if ((op == Operation::GuardLock ||
                   op == Operation::GuardAdopt) &&
                  mpts->size() == 1) {
                current.locks.add(*mpts->begin());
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
            if (auto dmpts = this->guard_mutexes(current, guard)) {
              for (MemoryLocation* mem : *dmpts) {
                current.locks.remove(mem);
              }
            }
          }
          auto smpts = (src_guard != nullptr)
                           ? this->guard_mutexes(current, src_guard)
                           : boost::none;
          if (dpts) {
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
          }
          if (spts && spts->size() == 1) {
            current.guard_mutexes.erase(*spts->begin());
          }
        } break;
        case Operation::GuardRelock: {
          if (auto mpts = this->guard_mutexes(current, guard)) {
            if (mpts->size() == 1) {
              current.locks.add(*mpts->begin());
            }
          }
        } break;
        case Operation::GuardUnlock: {
          if (auto mpts = this->guard_mutexes(current, guard)) {
            for (MemoryLocation* mem : *mpts) {
              current.locks.remove(mem);
            }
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
        case Operation::None: {
        } break;
      }
    }

    // Propagate to the successors
    for (auto it = bb->successor_begin(), et = bb->successor_end(); it != et;
         ++it) {
      ar::BasicBlock* succ = *it;
      auto in_it = bb_in.find(succ);
      if (in_it == bb_in.end()) {
        bb_in.emplace(succ, current);
        push(succ);
      } else {
        State joined = in_it->second;
        joined.join_with(current);
        if (!joined.equals(in_it->second)) {
          in_it->second = joined;
          push(succ);
        }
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
    if (op == Operation::Lock || op == Operation::GuardLock) {
      for (ar::Value* mutex : mutexes) {
        this->check_lock(call, mutex, this->points_to(mutex), call_context);
      }
    } else if (op == Operation::GuardRelock && guard != nullptr) {
      auto state_it = this->_states.find(call);
      boost::optional< PointsToSet > mpts =
          (state_it != this->_states.end())
              ? this->guard_mutexes(state_it->second, guard)
              : boost::none;
      this->check_lock(call, guard, mpts, call_context);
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

  auto pts = this->points_to(pointer);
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

void ConcurrencyChecker::check_lock(
    ar::CallBase* call,
    ar::Value* mutex,
    const boost::optional< PointsToSet >& pts,
    CallContext* call_context) {
  auto state_it = this->_states.find(call);
  if (state_it == this->_states.end() || state_it->second.locks.is_bottom()) {
    return;
  }
  const Lockset& locks = state_it->second.locks;

  Result result = Result::Ok;
  if (pts) {
    bool all_held =
        std::all_of(pts->begin(), pts->end(), [&](MemoryLocation* mem) {
          return locks.contains(mem);
        });
    bool any_held =
        std::any_of(pts->begin(), pts->end(), [&](MemoryLocation* mem) {
          return locks.contains(mem);
        });
    if (all_held) {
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
