/*******************************************************************************
 *
 * \file
 * \brief Use-after-move checker
 *
 * Author: Alternative Intelligence (NIKOS)
 *
 * Contact: https://github.com/alternative-intelligence-cp/nikos
 *
 ******************************************************************************/

#pragma once

#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <ikos/analyzer/analysis/memory_location.hpp>
#include <ikos/analyzer/analysis/pointer/value.hpp>
#include <ikos/analyzer/checker/checker.hpp>

namespace ikos {
namespace analyzer {

/// \brief Use-after-move checker
///
/// This checker reports dereferences of a pointer stored in an object that was
/// moved from. It relies on the convention of move-only types such as
/// std::unique_ptr: the move constructor and the move assignment operator
/// leave the source object with a null pointer.
///
/// The move constructors and move assignment operators (methods taking an
/// rvalue reference on their own class) are found by their mangled name, and
/// the memory locations of their source argument are recorded as moved from.
/// When a pointer is loaded from such a location and then dereferenced, the
/// checker reports an error if the value analysis proves that the pointer is
/// null, and a warning if it might be null. The nullity comes from the value
/// analysis, so the checks are flow-, path- and context-sensitive: a moved-from
/// object that is assigned again before being used is not reported.
///
/// Limitation: the checker cannot see moves performed by unknown functions,
/// and only reports dereferences (loads and stores), not calls passing the
/// null pointer to a library function. If the standard library asserts on a
/// moved-from dereference (libstdc++ assertions, enabled by default in
/// unoptimized builds), the accessor aborts before the dereference, which
/// is then unreachable: the checker reports it as a possible use after move
/// (a warning) rather than an error, since the assertion is the guard that
/// makes the path unreachable.
class MoveChecker final : public Checker {
private:
  using PointsToSet = core::PointsToSet< MemoryLocation* >;

private:
  /// \brief Memory locations of objects moved from, anywhere in the program
  std::unordered_set< MemoryLocation* > _moved_from;

  /// \brief Pointers loaded from a moved-from object, and the object locations
  std::unordered_map< Variable*, PointsToSet > _loaded_from_moved;

  /// \brief Defining statement of each variable, built on demand
  std::unordered_map< Variable*, ar::Statement* > _defs;

  /// \brief Returned variables of each function, built on demand
  std::unordered_map< ar::Function*, std::vector< Variable* > > _returns;

  /// \brief Whether _defs and _returns have been built
  bool _index_built = false;

public:
  /// \brief Constructor
  explicit MoveChecker(Context& ctx);

  /// \brief Get the checker name
  CheckerName name() const override;

  /// \brief Get the checker description
  const char* description() const override;

  /// \brief Check a statement
  void check(ar::Statement* stmt,
             const value::AbstractDomain& inv,
             CallContext* call_context) override;

private:
  /// \brief Return true if the given function is a move constructor or a move
  /// assignment operator
  static bool is_move_operation(ar::Function* fun);

  /// \brief Record the source object of a move
  void record_move(ar::CallBase* call, const value::AbstractDomain& inv);

  /// \brief Record the result of a statement loading or deriving a pointer
  /// from a moved-from object
  void record_pointer(ar::Statement* stmt, const value::AbstractDomain& inv);

  /// \brief Record the result of the call, if the callee returns a pointer
  /// loaded from a moved-from object (e.g, std::unique_ptr::operator*)
  void record_return(ar::ReturnValue* ret, CallContext* call_context);

  /// \brief Build the variable definition and function return indexes
  void build_index();

  /// \brief Resolve, by walking defining statements, whether the given
  /// variable holds a pointer loaded from a moved-from object
  ///
  /// The record_* methods propagate the information while statements are
  /// checked in execution order, but that misses chains whose return is
  /// unreachable in the moved-from context (for instance a standard
  /// library assertion in the accessor). This walks assignments, casts,
  /// shifts and call returns back to a recorded load instead.
  bool resolve_loaded(Variable* var,
                      PointsToSet& out,
                      std::unordered_set< Variable* >& visited);

  /// \brief Check a dereference of the given pointer
  void check_dereference(ar::Statement* stmt,
                         ar::Value* pointer,
                         bool is_write,
                         const value::AbstractDomain& inv,
                         CallContext* call_context);

  /// \brief Display a use-after-move check, if requested
  std::optional< LogMessage > display_uam_check(Result result,
                                                ar::Statement* stmt,
                                                ar::Value* pointer) const;

}; // end class MoveChecker

} // end namespace analyzer
} // end namespace ikos
