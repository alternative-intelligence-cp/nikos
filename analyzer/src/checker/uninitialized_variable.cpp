/*******************************************************************************
 *
 * \file
 * \brief Uninitialized variable checker implementation
 *
 * Author: Maxime Arthaud
 *
 * Contact: ikos@lists.nasa.gov
 *
 * Notices:
 *
 * Copyright (c) 2011-2019 United States Government as represented by the
 * Administrator of the National Aeronautics and Space Administration.
 * All Rights Reserved.
 *
 * Disclaimers:
 *
 * No Warranty: THE SUBJECT SOFTWARE IS PROVIDED "AS IS" WITHOUT ANY WARRANTY OF
 * ANY KIND, EITHER EXPRESSED, IMPLIED, OR STATUTORY, INCLUDING, BUT NOT LIMITED
 * TO, ANY WARRANTY THAT THE SUBJECT SOFTWARE WILL CONFORM TO SPECIFICATIONS,
 * ANY IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE,
 * OR FREEDOM FROM INFRINGEMENT, ANY WARRANTY THAT THE SUBJECT SOFTWARE WILL BE
 * ERROR FREE, OR ANY WARRANTY THAT DOCUMENTATION, IF PROVIDED, WILL CONFORM TO
 * THE SUBJECT SOFTWARE. THIS AGREEMENT DOES NOT, IN ANY MANNER, CONSTITUTE AN
 * ENDORSEMENT BY GOVERNMENT AGENCY OR ANY PRIOR RECIPIENT OF ANY RESULTS,
 * RESULTING DESIGNS, HARDWARE, SOFTWARE PRODUCTS OR ANY OTHER APPLICATIONS
 * RESULTING FROM USE OF THE SUBJECT SOFTWARE.  FURTHER, GOVERNMENT AGENCY
 * DISCLAIMS ALL WARRANTIES AND LIABILITIES REGARDING THIRD-PARTY SOFTWARE,
 * IF PRESENT IN THE ORIGINAL SOFTWARE, AND DISTRIBUTES IT "AS IS."
 *
 * Waiver and Indemnity:  RECIPIENT AGREES TO WAIVE ANY AND ALL CLAIMS AGAINST
 * THE UNITED STATES GOVERNMENT, ITS CONTRACTORS AND SUBCONTRACTORS, AS WELL
 * AS ANY PRIOR RECIPIENT.  IF RECIPIENT'S USE OF THE SUBJECT SOFTWARE RESULTS
 * IN ANY LIABILITIES, DEMANDS, DAMAGES, EXPENSES OR LOSSES ARISING FROM SUCH
 * USE, INCLUDING ANY DAMAGES FROM PRODUCTS BASED ON, OR RESULTING FROM,
 * RECIPIENT'S USE OF THE SUBJECT SOFTWARE, RECIPIENT SHALL INDEMNIFY AND HOLD
 * HARMLESS THE UNITED STATES GOVERNMENT, ITS CONTRACTORS AND SUBCONTRACTORS,
 * AS WELL AS ANY PRIOR RECIPIENT, TO THE EXTENT PERMITTED BY LAW.
 * RECIPIENT'S SOLE REMEDY FOR ANY SUCH MATTER SHALL BE THE IMMEDIATE,
 * UNILATERAL TERMINATION OF THIS AGREEMENT.
 *
 ******************************************************************************/

#include <unordered_map>

#include <ikos/analyzer/checker/uninitialized_variable.hpp>
#include <ikos/analyzer/support/cast.hpp>

namespace ikos {
namespace analyzer {

UninitializedVariableChecker::UninitializedVariableChecker(Context& ctx)
    : Checker(ctx) {}

CheckerName UninitializedVariableChecker::name() const {
  return CheckerName::UninitializedVariable;
}

const char* UninitializedVariableChecker::description() const {
  return "Uninitialized variable checker";
}

namespace {

/// \brief Return true if the operator is a bitwise "and" or "or"
bool is_and_or(ar::BinaryOperation::Operator op) {
  return op == ar::BinaryOperation::Operator::UAnd ||
         op == ar::BinaryOperation::Operator::UOr ||
         op == ar::BinaryOperation::Operator::SAnd ||
         op == ar::BinaryOperation::Operator::SOr;
}

/// \brief Return true if the given "and" or "or" with a constant is part of
/// the update of a bit-field
///
/// A compiler writes a bit-field by reading its storage unit, masking it,
/// setting the new bits and writing the unit back: within a basic block,
///
///   v = load p; r = v & c; ...; store p, f(r)
///
/// where f only applies "and" and "or". The unit may be uninitialized when
/// it is read: this is not a use of an uninitialized value.
bool is_bit_field_update(ar::BinaryOperation* inst) {
  ar::BasicBlock* bb = inst->parent();
  auto it = bb->begin();
  auto et = bb->end();

  // The frontend inserts bitcasts to change the sign of an integer or the
  // type a pointer points to: look through them
  std::unordered_map< ar::Value*, ar::Value* > casts;
  auto without_casts = [&casts](ar::Value* value) {
    for (auto c = casts.find(value); c != casts.end(); c = casts.find(value)) {
      value = c->second;
    }
    return value;
  };
  auto add_cast = [&casts](ar::Statement* stmt) {
    if (auto unary = dyn_cast< ar::UnaryOperation >(stmt)) {
      if (unary->op() == ar::UnaryOperation::Bitcast) {
        casts[unary->result()] = unary->operand();
      }
    }
  };

  // Find the load that defines the masked operand
  std::unordered_map< ar::Value*, ar::Value* > loads; // result -> pointer
  for (; it != et && *it != inst; ++it) {
    add_cast(*it);
    if (auto load = dyn_cast< ar::Load >(*it)) {
      loads[load->result()] = without_casts(load->operand());
    }
  }
  if (it == et) {
    return false;
  }
  ar::Value* masked =
      inst->left()->is_integer_constant() ? inst->right() : inst->left();
  auto loaded = loads.find(without_casts(masked));
  if (loaded == loads.end()) {
    return false;
  }
  ar::Value* pointer = loaded->second;

  // Follow the result up to a store at the same pointer
  ar::Value* current = inst->result();
  for (++it; it != et; ++it) {
    add_cast(*it);
    if (auto unary = dyn_cast< ar::UnaryOperation >(*it)) {
      if (unary->op() == ar::UnaryOperation::Bitcast &&
          unary->operand() == current) {
        current = unary->result();
      }
    } else if (auto bin = dyn_cast< ar::BinaryOperation >(*it)) {
      if (is_and_or(bin->op()) &&
          (bin->left() == current || bin->right() == current)) {
        current = bin->result();
      }
    } else if (auto store = dyn_cast< ar::Store >(*it)) {
      if (without_casts(store->pointer()) == pointer &&
          store->value() == current) {
        return true;
      }
    }
  }
  return false;
}

} // end anonymous namespace

void UninitializedVariableChecker::check(ar::Statement* stmt,
                                         const value::AbstractDomain& inv,
                                         CallContext* call_context) {
  if (inv.is_normal_flow_bottom()) {
    // Statement is unreachable
    // No checks
    return;
  }

  if (isa< ar::Assignment >(stmt)) {
    // Assignment propagate the undefinedness
    // No checks
    return;
  }

  // "And" and "Or" with a constant operand
  if (auto inst = dyn_cast< ar::BinaryOperation >(stmt)) {
    if (is_and_or(inst->op()) && (inst->left()->is_integer_constant() ||
                                  inst->right()->is_integer_constant())) {
      if (is_bit_field_update(inst)) {
        // The update of a bit-field reads its storage unit, which may be
        // uninitialized
        return;
      }

      // The analysis goes on after the statement (see
      // NumericalExecutionEngine::exec(ar::BinaryOperation*) and
      // core::scalar::CompositeDomain::int_apply): some bits of the result
      // may be defined, and compilers mask uninitialized values on purpose.
      // An operand that is not proven initialized is thus a warning.
      this->check_masked(stmt, inst->left(), inv, call_context);
      this->check_masked(stmt, inst->right(), inv, call_context);
      return;
    }
  }

  if (auto insert = dyn_cast< ar::InsertElement >(stmt)) {
    // InsertElement accepts undefined aggregate operands
    this->check_initialized(stmt, insert->offset(), inv, call_context);
    this->check_initialized(stmt, insert->element(), inv, call_context);
    return;
  }

  // Check each operand
  for (auto it = stmt->op_begin(), et = stmt->op_end(); it != et; ++it) {
    this->check_initialized(stmt, *it, inv, call_context);
  }
}

void UninitializedVariableChecker::check_initialized(
    ar::Statement* stmt,
    ar::Value* operand,
    const value::AbstractDomain& inv,
    CallContext* call_context) {
  if (auto result = this->check_initialized(operand, inv)) {
    this->display_initialized_check(*result, stmt, operand);
    this->display_invariant(*result, stmt, inv);
    this->_checks.insert(CheckKind::UninitializedVariable,
                         CheckerName::UninitializedVariable,
                         *result,
                         stmt,
                         call_context,
                         std::array< ar::Value*, 1 >{{operand}});
  }
}

void UninitializedVariableChecker::check_masked(
    ar::Statement* stmt,
    ar::Value* operand,
    const value::AbstractDomain& inv,
    CallContext* call_context) {
  auto result = this->check_initialized(operand, inv);
  if (!result || *result == Result::Ok) {
    return;
  }
  this->display_initialized_check(Result::Warning, stmt, operand);
  this->display_invariant(Result::Warning, stmt, inv);
  this->_checks.insert(CheckKind::UninitializedVariable,
                       CheckerName::UninitializedVariable,
                       Result::Warning,
                       stmt,
                       call_context,
                       std::array< ar::Value*, 1 >{{operand}});
}

boost::optional< Result > UninitializedVariableChecker::check_initialized(
    ar::Value* operand, const value::AbstractDomain& inv) {
  if (isa< ar::UndefinedConstant >(operand)) {
    return Result::Error;
  } else if (isa< ar::IntegerConstant >(operand)) {
    return boost::none;
  } else if (isa< ar::FloatConstant >(operand)) {
    return boost::none;
  } else if (isa< ar::NullConstant >(operand)) {
    return boost::none;
  } else if (isa< ar::StructConstant >(operand)) {
    return boost::none;
  } else if (isa< ar::ArrayConstant >(operand)) {
    return boost::none;
  } else if (isa< ar::VectorConstant >(operand)) {
    return boost::none;
  } else if (isa< ar::AggregateZeroConstant >(operand)) {
    return boost::none;
  } else if (isa< ar::FunctionPointerConstant >(operand)) {
    return Result::Ok;
  } else if (isa< ar::InlineAssemblyConstant >(operand)) {
    return Result::Ok;
  } else if (isa< ar::GlobalVariable >(operand)) {
    return Result::Ok;
  } else if (isa< ar::LocalVariable >(operand)) {
    return Result::Ok;
  } else if (auto iv = dyn_cast< ar::InternalVariable >(operand)) {
    Variable* var = _ctx.var_factory->get_internal(iv);
    core::Uninitialized uninit = inv.normal().uninit_to_uninitialized(var);

    if (uninit.is_uninitialized()) {
      return Result::Error;
    } else if (uninit.is_initialized()) {
      return Result::Ok;
    } else {
      return Result::Warning;
    }
  } else {
    ikos_unreachable("unreachable");
  }
}

void UninitializedVariableChecker::display_initialized_check(
    Result result, ar::Statement* stmt, ar::Value* operand) const {
  if (auto msg = this->display_check(result, stmt)) {
    *msg << "check_initialized(";
    operand->dump(msg->stream());
    *msg << ")\n";
  }
}

} // end namespace analyzer
} // end namespace ikos
