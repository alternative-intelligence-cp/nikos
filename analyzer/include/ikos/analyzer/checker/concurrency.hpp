/*******************************************************************************
 *
 * \file
 * \brief Concurrency checker
 *
 * Author: Alternative Intelligence (NIKOS)
 *
 * Contact: https://github.com/alternative-intelligence-cp/nikos
 *
 ******************************************************************************/

#pragma once

#include <vector>

#include <boost/container/flat_map.hpp>
#include <boost/container/flat_set.hpp>
#include <boost/optional.hpp>

#include <ikos/core/domain/lockset.hpp>

#include <ikos/analyzer/analysis/memory_location.hpp>
#include <ikos/analyzer/analysis/pointer/value.hpp>
#include <ikos/analyzer/checker/checker.hpp>

namespace ikos {
namespace analyzer {

/// \brief Concurrency checker
///
/// This checker reports accesses to shared memory (global variables and heap
/// blocks) that are not protected by a mutex, and acquisitions of a mutex that
/// is already held (self-deadlock).
///
/// It runs an intraprocedural lockset analysis on each function: the set of
/// mutexes definitely held at each statement, and the number of threads that
/// may be running. Mutexes are identified by the memory locations given by
/// the pointer analysis. The following operations are recognized:
///   * pthread_mutex_lock, pthread_mutex_unlock, pthread_create, pthread_join;
///   * std::mutex::lock, std::mutex::unlock;
///   * the constructors and destructors of std::lock_guard and
///     std::unique_lock, the guard object being used as the lock identity;
///   * std::thread::join, and the thread creation wrapper inserted by ikos-pp.
///
/// Limitations: the analysis is intraprocedural (a helper function called
/// while holding a lock starts with an empty lockset), the functions given as
/// start routines are only checked if they are entry points of the analysis,
/// and the checker does not know which other threads access a memory location.
/// The reports are therefore warnings: unprotected accesses to shared memory
/// when threads may be running, or in functions that use mutexes.
class ConcurrencyChecker final : public Checker {
private:
  using Lockset = core::LocksetDomain< MemoryLocation* >;
  using PointsToSet = core::PointsToSet< MemoryLocation* >;

  /// \brief Number of threads that may be running, or none if unknown
  using ThreadCount = boost::optional< unsigned >;

  /// \brief Abstract state of the intraprocedural analysis
  struct State {
    /// \brief Mutexes definitely held
    Lockset locks;

    /// \brief Objects definitely locked through a guard whose template
    /// arguments cannot be decoded
    ///
    /// Such a guard may wrap a `std::shared_lock`, so these objects may be held
    /// as reader locks only: they never protect a memory access. They only
    /// count for the deadlock check.
    Lockset unknown_locks;

    /// \brief Number of threads that may be running
    ThreadCount threads;

    /// \brief Mapping from a lock guard object to its underlying mutexes
    boost::container::flat_map< MemoryLocation*, PointsToSet > guard_mutexes;

    /// \brief Create the initial state: no lock held, unknown threads
    State()
        : locks(Lockset::top()),
          unknown_locks(Lockset::top()),
          threads(boost::none) {}

    void join_with(const State& other);
    bool equals(const State& other) const;
  };

  /// \brief Operation performed by a call statement
  enum class Operation {
    None,
    Lock,
    RecursiveLock,
    Unlock,
    GuardLock,
    GuardAdopt,
    GuardBind,
    GuardRelock,
    GuardUnlock,
    GuardRelease,
    GuardMove,
    GuardMoveAssign,
    GuardSwap,
    /// A guard operation that acquires no exclusive lock (for instance a
    /// `std::lock_guard`, `std::unique_lock` or `std::scoped_lock` wrapping
    /// only `std::shared_lock` objects, which holds reader locks): it counts as
    /// a use of mutexes, see `collect_functions`, but never changes the lockset
    ReaderGuard,
    /// The constructor of a guard whose template arguments cannot be decoded,
    /// which locks every object it is given. The guard is bound to them and
    /// they are recorded in `State::unknown_locks`: they count for the deadlock
    /// check, and never enter the exclusive lockset. It counts as a use of
    /// mutexes. (With `std::defer_lock`, `std::try_to_lock` or a timeout such
    /// a constructor is a `GuardBind`.)
    GuardUnknownLock,
    /// Same, for a constructor that takes `std::adopt_lock`: the guard takes
    /// over objects that are already locked. They leave the exclusive lockset
    /// at once, since the guard may be released where the function does not
    /// see it.
    GuardUnknownAdopt,
    /// `lock()` on a guard whose template arguments cannot be decoded: what the
    /// guard is bound to is recorded in `State::unknown_locks`
    GuardUnknownRelock,
    Create,
    Join,
  };

private:
  /// \brief State before each statement
  boost::container::flat_map< ar::Statement*, State > _states;

  /// \brief Functions used as thread start routines
  boost::container::flat_set< ar::Function* > _thread_functions;

  /// \brief Functions using mutexes
  boost::container::flat_set< ar::Function* > _uses_mutexes;

public:
  /// \brief Constructor
  explicit ConcurrencyChecker(Context& ctx);

  /// \brief Get the checker name
  CheckerName name() const override;

  /// \brief Get the checker description
  const char* description() const override;

  /// \brief Check a statement
  void check(ar::Statement* stmt,
             const value::AbstractDomain& inv,
             CallContext* call_context) override;

private:
  /// \brief Classify a call statement
  ///
  /// For a lock or unlock operation, `mutex` is set to the operand identifying
  /// the mutex. For a thread creation, `start_routine` is set to the function
  /// started, if known.
  Operation classify(ar::CallBase* call,
                     std::vector< ar::Value* >& mutexes,
                     ar::Value*& guard,
                     ar::Value*& src_guard,
                     ar::Function*& start_routine) const;

  /// \brief Resolve the mutexes associated with a guard object
  boost::optional< PointsToSet > guard_mutexes(const State& state,
                                               ar::Value* guard) const;

  /// \brief Return the memory locations pointed by the given value, or none
  /// if they are unknown
  boost::optional< PointsToSet > points_to(ar::Value* pointer) const;

  /// \brief Return memory locations the given value may point to, or none if
  /// none is known
  ///
  /// Unlike `points_to`, the set may be incomplete: the value may also point
  /// to unknown memory. `complete` tells if it is `points_to(pointer)`.
  boost::optional< PointsToSet > known_targets(ar::Value* pointer,
                                               bool& complete) const;

  /// \brief Collect the thread start routines and the functions using mutexes
  void collect_functions();

  /// \brief Run the intraprocedural analysis on the given function
  void analyze_function(ar::Function* fun);

  /// \brief Check a memory access
  void check_memory_access(ar::Statement* stmt,
                           ar::Value* pointer,
                           bool is_write,
                           CallContext* call_context);

  /// \brief Check the acquisition of a mutex
  ///
  /// \param pts Memory locations the operand may point to, if known
  /// \param complete False if the operand may also point to unknown memory
  void check_lock(ar::CallBase* call,
                  ar::Value* operand,
                  const boost::optional< PointsToSet >& pts,
                  bool complete,
                  CallContext* call_context);

}; // end class ConcurrencyChecker

} // end namespace analyzer
} // end namespace ikos
