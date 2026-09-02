/*******************************************************************************
 *
 * \file
 * \brief Use-after-move checker implementation
 *
 * Author: Alternative Intelligence (NIKOS)
 *
 * Contact: https://github.com/alternative-intelligence-cp/nikos
 *
 ******************************************************************************/

#include <llvm/ADT/StringRef.h>

#include <ikos/analyzer/analysis/literal.hpp>
#include <ikos/analyzer/checker/move_semantics.hpp>
#include <ikos/analyzer/json/helper.hpp>
#include <ikos/analyzer/support/cast.hpp>

namespace ikos {
namespace analyzer {

MoveChecker::MoveChecker(Context& ctx) : Checker(ctx) {}

CheckerName MoveChecker::name() const {
  return CheckerName::Uam;
}

const char* MoveChecker::description() const {
  return "Use-after-move checker";
}

bool MoveChecker::is_move_operation(ar::Function* fun) {
  // In the Itanium C++ ABI, a constructor or an assignment operator taking an
  // rvalue reference on its own class (e.g, `unique_ptr(unique_ptr&&)`) is
  // mangled with "C1EOS", "C2EOS" (constructors) or "aSEOS" (operator=),
  // "O" being the rvalue reference and "S" the substitution of the class.
  llvm::StringRef name = fun->name();
  return name.starts_with("_ZN") &&
         (name.contains("C1EOS") || name.contains("C2EOS") ||
          name.contains("aSEOS"));
}

void MoveChecker::check(ar::Statement* stmt,
                        const value::AbstractDomain& inv,
                        CallContext* call_context) {
  if (inv.is_normal_flow_bottom()) {
    return; // Unreachable
  }

  if (auto call = dyn_cast< ar::CallBase >(stmt)) {
    if (auto cst = dyn_cast< ar::FunctionPointerConstant >(call->called())) {
      if (is_move_operation(cst->function())) {
        this->record_move(call, inv);
      }
    }
  } else if (auto load = dyn_cast< ar::Load >(stmt)) {
    this->check_dereference(stmt, load->operand(), false, inv, call_context);
    this->record_pointer(stmt, inv);
  } else if (auto store = dyn_cast< ar::Store >(stmt)) {
    this->check_dereference(stmt, store->pointer(), true, inv, call_context);
  } else if (isa< ar::UnaryOperation >(stmt) || isa< ar::PointerShift >(stmt)) {
    this->record_pointer(stmt, inv);
  } else if (auto ret = dyn_cast< ar::ReturnValue >(stmt)) {
    this->record_return(ret, call_context);
  }
}

void MoveChecker::record_move(ar::CallBase* call,
                              const value::AbstractDomain& inv) {
  // The source object is the second argument (the first one is `this`)
  if (call->num_arguments() < 2 || !call->argument(1)->type()->is_pointer()) {
    return;
  }

  const ScalarLit& src = this->_lit_factory.get_scalar(call->argument(1));
  if (!src.is_pointer_var()) {
    return;
  }

  PointsToSet addrs = inv.normal().pointer_to_points_to(src.var());
  if (addrs.is_bottom() || addrs.is_top()) {
    return; // Unknown source
  }

  for (MemoryLocation* addr : addrs) {
    this->_moved_from.insert(addr);
  }
}

void MoveChecker::record_pointer(ar::Statement* stmt,
                                 const value::AbstractDomain& inv) {
  if (this->_moved_from.empty() || !stmt->has_result() ||
      !stmt->result()->type()->is_pointer()) {
    return;
  }
  auto result = dyn_cast< ar::InternalVariable >(stmt->result());
  if (result == nullptr) {
    return;
  }

  if (auto load = dyn_cast< ar::Load >(stmt)) {
    // Pointer loaded from an object: record it if the object was moved from
    const ScalarLit& ptr = this->_lit_factory.get_scalar(load->operand());
    if (!ptr.is_pointer_var()) {
      return;
    }
    PointsToSet addrs = inv.normal().pointer_to_points_to(ptr.var());
    if (addrs.is_bottom() || addrs.is_top()) {
      return;
    }
    PointsToSet moved = PointsToSet::empty();
    for (MemoryLocation* addr : addrs) {
      if (this->_moved_from.count(addr) != 0) {
        moved.add(addr);
      }
    }
    if (!moved.is_empty()) {
      this->_loaded_from_moved.insert_or_assign(_ctx.var_factory->get_internal(
                                                    result),
                                                moved);
    }
  } else {
    // Pointer derived from a recorded pointer (cast or shift)
    ar::Value* operand = nullptr;
    if (auto unary = dyn_cast< ar::UnaryOperation >(stmt)) {
      operand = unary->operand();
    } else if (auto shift = dyn_cast< ar::PointerShift >(stmt)) {
      operand = shift->pointer();
    }
    auto iv = dyn_cast_or_null< ar::InternalVariable >(operand);
    if (iv == nullptr) {
      return;
    }
    auto it = this->_loaded_from_moved.find(_ctx.var_factory->get_internal(iv));
    if (it != this->_loaded_from_moved.end()) {
      this->_loaded_from_moved.insert_or_assign(_ctx.var_factory->get_internal(
                                                    result),
                                                it->second);
    }
  }
}

void MoveChecker::record_return(ar::ReturnValue* ret,
                                CallContext* call_context) {
  if (!ret->has_operand() || call_context == nullptr || call_context->empty()) {
    return;
  }

  auto operand = dyn_cast< ar::InternalVariable >(ret->operand());
  if (operand == nullptr) {
    return;
  }
  auto it =
      this->_loaded_from_moved.find(_ctx.var_factory->get_internal(operand));
  if (it == this->_loaded_from_moved.end()) {
    return;
  }

  // The result of the call site inherits the pointer
  ar::CallBase* call = call_context->call();
  if (call == nullptr || !call->has_result()) {
    return;
  }
  auto result = dyn_cast< ar::InternalVariable >(call->result());
  if (result != nullptr) {
    this->_loaded_from_moved.insert_or_assign(_ctx.var_factory->get_internal(
                                                  result),
                                              it->second);
  }
}

void MoveChecker::check_dereference(ar::Statement* stmt,
                                    ar::Value* pointer,
                                    bool is_write,
                                    const value::AbstractDomain& inv,
                                    CallContext* call_context) {
  auto iv = dyn_cast< ar::InternalVariable >(pointer);
  if (iv == nullptr) {
    return;
  }
  Variable* var = _ctx.var_factory->get_internal(iv);
  auto it = this->_loaded_from_moved.find(var);
  if (it == this->_loaded_from_moved.end()) {
    return; // Not loaded from a moved-from object
  }

  Result result;
  if (inv.normal().nullity_is_null(var)) {
    result = Result::Error;
  } else if (inv.normal().nullity_is_non_null(var)) {
    result = Result::Ok;
  } else {
    result = Result::Warning;
  }

  if (auto msg = this->display_uam_check(result, stmt, pointer)) {
    if (result == Result::Error) {
      *msg << ": use after move, the pointer is null\n";
    } else if (result == Result::Warning) {
      *msg << ": possible use after move, the pointer might be null\n";
    } else {
      *msg << ": the pointer is not null\n";
    }
  }

  JsonDict info;
  info.put("access_kind", to_json(is_write ? "write" : "read"));
  JsonList moved_from;
  for (MemoryLocation* addr : it->second) {
    moved_from.add(this->_ctx.output_db->memory_locations.insert(addr));
  }
  info.put("moved_from", moved_from);

  this->_checks.insert(CheckKind::UseAfterMove,
                       CheckerName::Uam,
                       result,
                       stmt,
                       call_context,
                       {pointer},
                       info);
}

std::optional< LogMessage > MoveChecker::display_uam_check(
    Result result, ar::Statement* stmt, ar::Value* pointer) const {
  auto msg = this->display_check(result, stmt);
  if (msg) {
    *msg << "check_uam(";
    pointer->dump(msg->stream());
    *msg << ")";
  }
  return msg;
}

} // end namespace analyzer
} // end namespace ikos
