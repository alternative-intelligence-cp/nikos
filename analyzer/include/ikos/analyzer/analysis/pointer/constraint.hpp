/******************************************************************************
 *
 * \file
 * \brief Pointer constraints generation
 *
 * Author: Jorge A. Navas
 *
 * Contributors: Maxime Arthaud
 *               Clement Decoodt
 *               Thomas Bailleux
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

#pragma once

#include <algorithm>
#include <vector>

#include <ikos/core/domain/pointer/solver.hpp>

#include <ikos/ar/semantic/code.hpp>
#include <ikos/ar/semantic/data_layout.hpp>
#include <ikos/ar/semantic/function.hpp>
#include <ikos/ar/semantic/statement.hpp>
#include <ikos/ar/semantic/statement_visitor.hpp>
#include <ikos/ar/verify/type.hpp>

#include <ikos/analyzer/analysis/context.hpp>
#include <ikos/analyzer/analysis/literal.hpp>
#include <ikos/analyzer/analysis/memory_location.hpp>
#include <ikos/analyzer/analysis/pointer/value.hpp>
#include <ikos/analyzer/analysis/variable.hpp>
#include <ikos/analyzer/exception.hpp>
#include <ikos/analyzer/support/cast.hpp>

namespace ikos {
namespace analyzer {

/// \brief Pointer constraint
using PointerConstraint =
    core::pointer::Constraint< Variable*, MemoryLocation* >;

/// \brief System of pointer constraints
class PointerConstraints {
private:
  /// \brief System of pointer constraints
  core::pointer::ConstraintSystem< Variable*, MemoryLocation* > _system;

  /// \brief Bit-width of pointers
  uint64_t _bit_width;

public:
  /// \brief Constructor
  explicit PointerConstraints(const ar::DataLayout& dl);

  /// \brief No copy constructor
  PointerConstraints(const PointerConstraints&) = delete;

  /// \brief No move constructor
  PointerConstraints(PointerConstraints&&) = delete;

  /// \brief No copy assignment operator
  PointerConstraints& operator=(const PointerConstraints&) = delete;

  /// \brief No move assignment operator
  PointerConstraints& operator=(PointerConstraints&&) = delete;

  /// \brief Destructor
  ~PointerConstraints();

  /// \brief Add a pointer constraint
  void add(std::unique_ptr< PointerConstraint > cst);

  /// \brief Solve pointer constraints
  void solve();

  /// \brief Export results
  void results(PointerInfo&) const;

  /// \brief Dump the pointer constraints, for debugging purpose
  void dump(std::ostream&) const;

}; // end class PointerConstraints

/// \brief Generate points-to constraints for a given ar::Code*
template < typename CodeInvariants >
class PointerConstraintsGenerator {
private:
  using AbstractDomainT = typename CodeInvariants::AbstractDomainT;

private:
  using MachineIntLinearExpression =
      core::LinearExpression< MachineInt, Variable* >;
  using VarOp = core::pointer::VariableOperand< Variable*, MemoryLocation* >;
  using AddrOp = core::pointer::AddressOperand< Variable*, MemoryLocation* >;
  using UnknownOp = core::pointer::UnknownOperand< Variable*, MemoryLocation* >;
  using AssignCst =
      core::pointer::AssignConstraint< Variable*, MemoryLocation* >;
  using StoreCst = core::pointer::StoreConstraint< Variable*, MemoryLocation* >;
  using LoadCst = core::pointer::LoadConstraint< Variable*, MemoryLocation* >;

private:
  /// \brief Analysis context
  Context& _ctx;

  /// \brief Data layout
  const ar::DataLayout& _data_layout;

  /// \brief System of pointer constraints
  PointerConstraints& _csts;

  /// \brief Information about function pointers, or null
  const PointerInfo* _function_pointer;

public:
  /// \brief Constructor
  PointerConstraintsGenerator(Context& ctx,
                              PointerConstraints& csts,
                              const PointerInfo* function_pointer = nullptr)
      : _ctx(ctx),
        _data_layout(ctx.bundle->data_layout()),
        _csts(csts),
        _function_pointer(function_pointer) {}

  /// \brief Add pointer constraints for a function definition
  ///
  /// \param function The function
  /// \param invariants Numerical invariants for each basic block
  void process_function_def(ar::Function* function,
                            const CodeInvariants& invariants) {
    this->process_function_decl(function);

    if (std::find(_ctx.opts.entry_points.begin(),
                  _ctx.opts.entry_points.end(),
                  function) != _ctx.opts.entry_points.end()) {
      // An entry point is called by code that is not in the bundle: its
      // parameters are unknown, even if the bundle also calls it.
      this->process_unknown_params(function);
    }

    for (ar::BasicBlock* bb : *function->body()) {
      BasicBlockVisitor vis(this->_ctx,
                            this->_csts,
                            this->_function_pointer,
                            invariants,
                            invariants.entry(bb));
      vis.process(bb);
    }
  }

  /// \brief Add pointer constraints for a function declaration
  void process_function_decl(ar::Function* function) {
    Variable* fun_ptr = _ctx.var_factory->get_function_ptr(function);
    MemoryLocation* fun_addr = _ctx.mem_factory->get_function(function);
    this->_csts.add(
        AssignCst::create(fun_ptr, AddrOp::create(fun_addr, zero())));
  }

  /// \brief Add pointer constraints for a global variable definition
  ///
  /// \param gv The global variable
  /// \param invariants Numerical invariants for each basic block
  void process_global_var_def(ar::GlobalVariable* gv,
                              const CodeInvariants& invariants) {
    this->process_global_var_decl(gv);

    for (ar::BasicBlock* bb : *gv->initializer()) {
      BasicBlockVisitor vis(this->_ctx,
                            this->_csts,
                            this->_function_pointer,
                            invariants,
                            invariants.entry(bb));
      vis.process(bb);
    }
  }

  /// \brief Add pointer constraints for a global variable declaration
  void process_global_var_decl(ar::GlobalVariable* gv) {
    Variable* gv_ptr = _ctx.var_factory->get_global(gv);
    MemoryLocation* gv_addr = _ctx.mem_factory->get_global(gv);
    this->_csts.add(AssignCst::create(gv_ptr, AddrOp::create(gv_addr, zero())));

    if (gv->is_declaration()) {
      // The global variable is defined (and initialized) by code that is not
      // in the bundle: the pointers it holds are unknown.
      this->_csts.add(StoreCst::create(gv_ptr, UnknownOp::create()));
    }
  }

  /// \brief Mark the parameters of a function as unknown
  ///
  /// For a function that unavailable code may call: an entry point, or a
  /// function whose address is given to unavailable code.
  void process_unknown_params(ar::Function* function) {
    LiteralFactory& lit_factory = *_ctx.lit_factory;
    for (auto it = function->param_begin(), et = function->param_end();
         it != et;
         ++it) {
      const Literal& param = lit_factory.get(*it);
      if (param.is_scalar()) {
        if (param.scalar().is_pointer_var()) {
          this->_csts.add(
              AssignCst::create(param.scalar().var(), UnknownOp::create()));
        }
      } else if (param.is_aggregate() && param.aggregate().is_var()) {
        auto var = cast< InternalVariable >(param.aggregate().var());
        auto addr = _ctx.mem_factory->get_aggregate(var->internal_var());
        this->_csts.add(AssignCst::create(var, AddrOp::create(addr, zero())));
        this->_csts.add(StoreCst::create(var, UnknownOp::create()));
      }
    }
  }

private:
  /// \name Implementation
  /// @{

  /// \brief Return the interval [0, 0]
  MachineIntInterval zero() const {
    return MachineIntInterval(
        MachineInt::zero(this->_data_layout.pointers.bit_width, Unsigned));
  }

  /// \brief Visit all statements of an ar::BasicBlock*
  class BasicBlockVisitor {
  private:
    /// \brief Analysis context
    Context& _ctx;

    /// \brief Data layout
    const ar::DataLayout& _data_layout;

    /// \brief Literal factory
    LiteralFactory& _lit_factory;

    /// \brief System of pointer constraints
    PointerConstraints& _csts;

    /// \brief Information about function pointers
    const PointerInfo* _function_pointer;

    /// \brief Numerical invariants before for each basic block
    const CodeInvariants& _invariants;

    /// \brief Current invariant
    AbstractDomainT _inv;

  public:
    /// \brief Constructor
    BasicBlockVisitor(Context& ctx,
                      PointerConstraints& csts,
                      const PointerInfo* function_pointer,
                      const CodeInvariants& invariants,
                      AbstractDomainT inv)
        : _ctx(ctx),
          _data_layout(ctx.bundle->data_layout()),
          _lit_factory(*ctx.lit_factory),
          _csts(csts),
          _function_pointer(function_pointer),
          _invariants(invariants),
          _inv(std::move(inv)) {}

    /// \brief Return the interval [0, 0]
    MachineIntInterval zero() const {
      return MachineIntInterval(
          MachineInt::zero(this->_data_layout.pointers.bit_width, Unsigned));
    }

    /// \brief Generate points-to constraint for the given basic block
    void process(ar::BasicBlock* bb) {
      for (ar::Statement* stmt : *bb) {
        // Generate pointer constraints for the statement
        ar::apply_visitor(*this, stmt);

        // Propagate the invariant
        this->_inv =
            this->_invariants.analyze_statement(stmt, std::move(this->_inv));
      }
    }

  private:
    /// \brief Perform a memory copy from `src` to `dest`
    void mem_copy(Variable* dest, Variable* src) {
      // Create a temporary variable
      ar::PointerType* void_ptr_ty =
          ar::PointerType::get(_ctx.bundle->context(),
                               ar::VoidType::get(_ctx.bundle->context()));
      Variable* tmp = _ctx.var_factory->create_unnamed_shadow(void_ptr_ty);

      // tmp = *src
      this->_csts.add(LoadCst::create(tmp, VarOp::create(src, zero())));

      // *dest = tmp
      this->_csts.add(StoreCst::create(dest, VarOp::create(tmp, zero())));
    }

    /// \brief Assign `lhs = rhs`
    void assign(const ScalarLit& lhs, const ScalarLit& rhs) {
      if (!lhs.is_pointer_var()) {
        return;
      }

      if (rhs.is_machine_int()) {
        ikos_unreachable("assignment from integer to pointer");
      } else if (rhs.is_floating_point()) {
        ikos_unreachable("assignment from float to pointer");
      } else if (rhs.is_null() || rhs.is_undefined()) {
        return;
      } else if (rhs.is_machine_int_var()) {
        ikos_unreachable("assignment from integer to pointer");
      } else if (rhs.is_floating_point_var()) {
        ikos_unreachable("assignment from float to pointer");
      } else if (rhs.is_pointer_var()) {
        this->_csts.add(
            AssignCst::create(lhs.var(), VarOp::create(rhs.var(), zero())));
      } else {
        ikos_unreachable("unreachable");
      }
    }

  private:
    /// @}
    /// \name Helpers for unknown pointers
    /// @{

    /// \brief Assign an unknown pointer to `lhs`
    ///
    /// For a variable defined by code or data that is not in the bundle. If
    /// `lhs` is an aggregate, its memory may hold unknown pointers.
    void assign_unknown(const Literal& lhs) {
      if (lhs.is_scalar()) {
        if (lhs.scalar().is_pointer_var()) {
          this->_csts.add(
              AssignCst::create(lhs.scalar().var(), UnknownOp::create()));
        }
      } else if (lhs.is_aggregate()) {
        if (lhs.aggregate().is_var()) {
          this->_csts.add(
              StoreCst::create(this->aggregate_pointer(lhs.aggregate()),
                               UnknownOp::create()));
        }
      } else {
        ikos_unreachable("unreachable");
      }
    }

    /// \brief The memory pointed by `value` may now hold unknown pointers
    ///
    /// For a memory that code which is not in the bundle may write.
    void mem_write_unknown(ar::Value* value) {
      if (!value->type()->is_pointer()) {
        return;
      }

      const ScalarLit& ptr = this->_lit_factory.get_scalar(value);
      if (ptr.is_pointer_var()) {
        this->_csts.add(StoreCst::create(ptr.var(), UnknownOp::create()));
      }
    }

  private:
    /// @}
    /// \name Helpers for aggregate (struct,array) statements
    /// @{

    /// \brief Return a pointer to the symbolic location of the aggregate in
    /// memory
    InternalVariable* aggregate_pointer(const AggregateLit& aggregate) {
      ikos_assert_msg(aggregate.is_var(), "aggregate is not a variable");

      auto var = cast< InternalVariable >(aggregate.var());
      auto addr = _ctx.mem_factory->get_aggregate(var->internal_var());
      this->_csts.add(AssignCst::create(var, AddrOp::create(addr, zero())));
      return var;
    }

    /// \brief Write an aggregate in the memory
    void mem_write_aggregate(Variable* ptr, const AggregateLit& aggregate) {
      if (aggregate.is_cst()) {
        // In theory, we should add stores at `ptr + field.offset` instead of
        // `ptr`, but the pointer analysis ignores offsets.
        for (const auto& field : aggregate.fields()) {
          if (field.value.is_var()) {
            this->_csts.add(
                StoreCst::create(ptr,
                                 VarOp::create(field.value.var(), zero())));
          }
        }
      } else if (aggregate.is_zero() || aggregate.is_undefined()) {
        return; // nothing to do
      } else if (aggregate.is_var()) {
        this->mem_copy(ptr, this->aggregate_pointer(aggregate));
      } else {
        ikos_unreachable("unreachable");
      }
    }

  private:
    /// \brief Aggregate assignment `lhs = rhs`
    void assign(const AggregateLit& lhs, const AggregateLit& rhs) {
      ikos_assert_msg(lhs.is_var(), "left hand side is not a variable");

      this->mem_write_aggregate(this->aggregate_pointer(lhs), rhs);
    }

    /// \brief Assignment `lhs = rhs`
    void assign(const Literal& lhs, const Literal& rhs) {
      if (lhs.is_scalar()) {
        ikos_assert_msg(rhs.is_scalar(), "unexpected right hand side");
        this->assign(lhs.scalar(), rhs.scalar());
      } else if (lhs.is_aggregate()) {
        ikos_assert_msg(rhs.is_aggregate(), "unexpected right hand side");
        this->assign(lhs.aggregate(), rhs.aggregate());
      } else {
        ikos_unreachable("unreachable");
      }
    }

  public:
    // Statement visitor
    using ResultType = void;

    void operator()(ar::Assignment* s) {
      this->assign(this->_lit_factory.get(s->result()),
                   this->_lit_factory.get(s->operand()));
    }

    void operator()(ar::UnaryOperation* s) {
      switch (s->op()) {
        case ar::UnaryOperation::UIToPtr:
        case ar::UnaryOperation::SIToPtr: {
          // Cast from int to ptr (for instance: int x = 5; int *px = x;)
          uint64_t bit_width = this->_data_layout.pointers.bit_width;
          const ScalarLit& lhs = this->_lit_factory.get_scalar(s->result());
          const ScalarLit& rhs = this->_lit_factory.get_scalar(s->operand());

          if (rhs.is_undefined()) {
            this->_csts.add(
                AssignCst::create(lhs.var(),
                                  AddrOp::create(_ctx.mem_factory
                                                     ->get_absolute_zero(),
                                                 MachineIntInterval::top(
                                                     bit_width, Unsigned))));
          } else if (rhs.is_machine_int()) {
            auto offset = rhs.machine_int().cast(bit_width, Unsigned);
            this->_csts.add(
                AssignCst::create(lhs.var(),
                                  AddrOp::create(_ctx.mem_factory
                                                     ->get_absolute_zero(),
                                                 MachineIntInterval(offset))));
          } else if (rhs.is_machine_int_var()) {
            auto offset_intv =
                this->_inv.normal().int_to_interval(rhs.var()).cast(bit_width,
                                                                    Unsigned);
            this->_csts.add(
                AssignCst::create(lhs.var(),
                                  AddrOp::create(_ctx.mem_factory
                                                     ->get_absolute_zero(),
                                                 offset_intv)));
          } else {
            ikos_unreachable("unexpected operand");
          }
        } break;
        case ar::UnaryOperation::Bitcast: {
          if (s->result()->type()->is_pointer()) {
            // Pointer cast
            ikos_assert(s->operand()->type()->is_pointer());
            this->assign(this->_lit_factory.get_scalar(s->result()),
                         this->_lit_factory.get_scalar(s->operand()));
          }
        } break;
        default:
          break;
      }
    }

    void operator()(ar::BinaryOperation*) {}

    void operator()(ar::Comparison*) {}

    void operator()(ar::ReturnValue* s) {
      if (!s->has_operand()) {
        return;
      }

      Variable* ret_var = _ctx.var_factory->get_return(s->code()->function());
      const Literal& rhs = this->_lit_factory.get(s->operand());

      if (rhs.is_scalar()) {
        if (rhs.scalar().is_pointer_var()) {
          this->_csts.add(
              AssignCst::create(ret_var,
                                VarOp::create(rhs.scalar().var(), zero())));
        }
      } else if (rhs.is_aggregate()) {
        this->mem_write_aggregate(ret_var, rhs.aggregate());
      } else {
        ikos_unreachable("unreachable");
      }
    }

    void operator()(ar::Unreachable*) {}

    void operator()(ar::Allocate* s) {
      Variable* local_var = _ctx.var_factory->get_local(s->result());
      MemoryLocation* local_addr = _ctx.mem_factory->get_local(s->result());
      this->_csts.add(
          AssignCst::create(local_var, AddrOp::create(local_addr, zero())));
    }

    void operator()(ar::PointerShift* s) {
      const ScalarLit& lhs = this->_lit_factory.get_scalar(s->result());
      const ScalarLit& base = this->_lit_factory.get_scalar(s->pointer());
      ikos_assert_msg(lhs.is_pointer_var(),
                      "left hand side is not a pointer variable");

      if (base.is_undefined()) {
        uint64_t bit_width = this->_data_layout.pointers.bit_width;
        this->_csts.add(AssignCst::create(
            lhs.var(),
            AddrOp::create(_ctx.mem_factory->get_absolute_zero(),
                           MachineIntInterval::top(bit_width, Unsigned))));
        return;
      }

      uint64_t bit_width = this->_data_layout.pointers.bit_width;
      MachineIntLinearExpression offset_expr(
          MachineInt::zero(bit_width, Unsigned));
      bool has_undef_offset = false;

      for (auto it = s->term_begin(), et = s->term_end(); it != et; ++it) {
        auto term = *it;
        const ScalarLit& offset = this->_lit_factory.get_scalar(term.second);

        if (offset.is_undefined()) {
          has_undef_offset = true;
          break;
        } else if (offset.is_machine_int()) {
          offset_expr.add(
              mul(term.first, offset.machine_int().cast(bit_width, Unsigned)));
        } else if (offset.is_machine_int_var()) {
          offset_expr.add(term.first, offset.var());
        } else {
          ikos_unreachable("unreachable");
        }
      }

      MachineIntInterval offset_intv =
          has_undef_offset
              ? MachineIntInterval::top(bit_width, Unsigned)
              : this->_inv.normal().int_to_interval(offset_expr);
      if (offset_intv.is_bottom()) {
        offset_intv = MachineIntInterval::top(bit_width, Unsigned);
      }
      if (base.is_null()) {
        this->_csts.add(
            AssignCst::create(lhs.var(),
                              AddrOp::create(_ctx.mem_factory
                                                 ->get_absolute_zero(),
                                             offset_intv)));
      } else {
        this->_csts.add(
            AssignCst::create(lhs.var(),
                              VarOp::create(base.var(), offset_intv)));
      }
    }

    void operator()(ar::Load* s) {
      const ScalarLit& ptr = this->_lit_factory.get_scalar(s->operand());
      const Literal& result = this->_lit_factory.get(s->result());

      if (!ptr.is_pointer_var()) {
        return;
      }

      if (result.is_scalar()) {
        const ScalarLit& lhs = result.scalar();
        ikos_assert_msg(lhs.is_var(), "left hand side is not a variable");

        if (lhs.is_pointer_var()) {
          this->_csts.add(
              LoadCst::create(lhs.var(), VarOp::create(ptr.var(), zero())));
        }
      } else if (result.is_aggregate()) {
        const AggregateLit& lhs = result.aggregate();
        ikos_assert_msg(lhs.is_var(), "left hand side is not a variable");

        this->mem_copy(this->aggregate_pointer(lhs), ptr.var());
      } else {
        ikos_unreachable("unexpected left hand side");
      }
    }

    void operator()(ar::Store* s) {
      const ScalarLit& ptr = this->_lit_factory.get_scalar(s->pointer());
      const Literal& val = this->_lit_factory.get(s->value());

      if (!ptr.is_pointer_var()) {
        return;
      }

      if (val.is_scalar()) {
        const ScalarLit& rhs = val.scalar();

        if (rhs.is_pointer_var()) {
          this->_csts.add(
              StoreCst::create(ptr.var(), VarOp::create(rhs.var(), zero())));
        }
      } else if (val.is_aggregate()) {
        this->mem_write_aggregate(ptr.var(), val.aggregate());
      } else {
        ikos_unreachable("unexpected right hand side");
      }
    }

    void operator()(ar::ExtractElement* s) {
      const Literal& lhs = this->_lit_factory.get(s->result());
      const AggregateLit& rhs =
          this->_lit_factory.get_aggregate(s->aggregate());
      ikos_assert_msg(rhs.is_var(), "right hand side is not a variable");

      Variable* rhs_ptr = this->aggregate_pointer(rhs);

      if (lhs.is_scalar()) {
        ikos_assert_msg(lhs.scalar().is_var(),
                        "left hand side is not a variable");

        if (lhs.scalar().is_pointer_var()) {
          this->_csts.add(LoadCst::create(lhs.scalar().var(),
                                          VarOp::create(rhs_ptr, zero())));
        }
      } else if (lhs.is_aggregate()) {
        ikos_assert_msg(lhs.aggregate().is_var(),
                        "left hand side is not a variable");

        Variable* lhs_ptr = this->aggregate_pointer(lhs.aggregate());
        this->mem_copy(lhs_ptr, rhs_ptr);
      } else {
        ikos_unreachable("unexpected left hand side");
      }
    }

    void operator()(ar::InsertElement* s) {
      const AggregateLit& lhs = this->_lit_factory.get_aggregate(s->result());
      const AggregateLit& rhs =
          this->_lit_factory.get_aggregate(s->aggregate());
      const Literal& element = this->_lit_factory.get(s->element());
      ikos_assert_msg(lhs.is_var(), "left hand side is not a variable");

      Variable* lhs_ptr = this->aggregate_pointer(lhs);

      // first, copy the aggregate value
      this->mem_write_aggregate(lhs_ptr, rhs);

      // then insert the element
      if (element.is_scalar()) {
        if (element.scalar().is_pointer_var()) {
          this->_csts.add(
              StoreCst::create(lhs_ptr,
                               VarOp::create(element.scalar().var(), zero())));
        }
      } else if (element.is_aggregate()) {
        this->mem_write_aggregate(lhs_ptr, element.aggregate());
      } else {
        ikos_unreachable("unexpected element operand");
      }
    }

    void operator()(ar::ShuffleVector* s) {
      const AggregateLit& lhs = this->_lit_factory.get_aggregate(s->result());
      const AggregateLit& left = this->_lit_factory.get_aggregate(s->left());
      const AggregateLit& right = this->_lit_factory.get_aggregate(s->right());
      ikos_assert_msg(lhs.is_var(), "left hand side is not a variable");

      Variable* lhs_ptr = this->aggregate_pointer(lhs);
      this->mem_write_aggregate(lhs_ptr, left);
      this->mem_write_aggregate(lhs_ptr, right);
    }

    void operator()(ar::LandingPad* s) {
      // The exception object comes from the code that raised it
      this->assign_unknown(this->_lit_factory.get(s->result()));
    }

    void operator()(ar::Resume*) {}

    void operator()(ar::CallBase* s) {
      // Collect potential callees
      std::vector< MemoryLocation* > callees;
      bool unknown_callee = false;

      ar::Value* called = s->called();
      if (auto ptr = dyn_cast< ar::InternalVariable >(called)) {
        Variable* ptr_var = _ctx.var_factory->get_internal(ptr);

        if (!this->_function_pointer) {
          // Function pointer analysis: the callees are what it computes, so
          // they are unknown at this stage
          this->process_unknown_call(s);
          return;
        }

        PointerAbsValue callee = this->_function_pointer->get(ptr_var);

        if (callee.is_bottom()) {
          // No information on the callees
          this->process_unknown_call(s);
          return;
        }

        PointsToSet points_to = callee.points_to();

        if (points_to.is_top()) {
          // The callee may be unknown code. The callees found, if any, are
          // still possible callees.
          unknown_callee = true;
          points_to = this->_function_pointer->known_targets(ptr_var);
        }

        if (!points_to.is_top() && !points_to.is_bottom()) {
          std::copy(points_to.begin(),
                    points_to.end(),
                    std::back_inserter(callees));
        }
      } else if (auto cst = dyn_cast< ar::FunctionPointerConstant >(called)) {
        callees.push_back(_ctx.mem_factory->get_function(cst->function()));
      } else {
        // undefined, null, inline asm, global or local variable
        this->process_unknown_call(s);
        return;
      }

      // Add pointer constraints for each possible callee
      for (MemoryLocation* mem : callees) {
        // Check if the callee is a function
        if (!isa< FunctionMemoryLocation >(mem)) {
          unknown_callee = true;
          continue;
        }

        ar::Function* fun = cast< FunctionMemoryLocation >(mem)->function();

        if (!ar::TypeVerifier::is_valid_call(s, fun->type())) {
          // Ill-formed function call, ignore callee.
          // This could be because of an imprecision of the pointer analysis.
          unknown_callee = true;
          continue;
        }

        if (fun->is_declaration()) {
          // External call
          this->process_extern_call(s, fun);
        } else if (fun->is_definition()) {
          this->process_intern_call(s, fun);
        } else {
          ikos_unreachable("unreachable");
        }
      }

      if (unknown_callee) {
        this->process_unknown_call(s);
      }
    }

    void process_extern_call(ar::CallBase* s, ar::Function* fun) {
      if (fun->is_intrinsic()) {
        this->process_intrinsic_call(s, fun->intrinsic_id());
      } else {
        this->process_unknown_call(s);
      }
    }

    /// \brief Add pointer constraints for a call to code that is not in the
    /// bundle, or to an unknown callee
    ///
    /// The result is unknown. The memory pointed by a pointer argument may
    /// hold unknown pointers after the call (as the value analysis forgets
    /// it, see NumericalExecutionEngine::exec_unknown_call). A function given
    /// as an argument may be called back with unknown arguments.
    void process_unknown_call(ar::CallBase* s) {
      for (auto it = s->arg_begin(), et = s->arg_end(); it != et; ++it) {
        ar::Value* arg = *it;

        if (!arg->type()->is_pointer()) {
          continue;
        }

        this->mem_write_unknown(arg);
        this->process_callback(arg);
      }

      this->assign_unknown_call_result(s);
    }

    /// \brief Mark the result of the call as unknown
    void assign_unknown_call_result(ar::CallBase* s) {
      if (s->has_result()) {
        this->assign_unknown(this->_lit_factory.get(s->result()));
      }
    }

    /// \brief The functions `arg` points to may be called by code that is not
    /// in the bundle: their parameters are unknown
    void process_callback(ar::Value* arg) {
      std::vector< ar::Function* > functions;

      if (auto cst = dyn_cast< ar::FunctionPointerConstant >(arg)) {
        functions.push_back(cst->function());
      } else if (auto iv = dyn_cast< ar::InternalVariable >(arg)) {
        if (!this->_function_pointer) {
          return;
        }

        PointsToSet points_to =
            this->_function_pointer->get(_ctx.var_factory->get_internal(iv))
                .points_to();

        if (points_to.is_top() || points_to.is_bottom()) {
          return;
        }

        for (MemoryLocation* mem : points_to) {
          if (auto fun_mem = dyn_cast< FunctionMemoryLocation >(mem)) {
            functions.push_back(fun_mem->function());
          }
        }
      }

      for (ar::Function* fun : functions) {
        if (!fun->is_definition()) {
          continue;
        }

        for (auto it = fun->param_begin(), et = fun->param_end(); it != et;
             ++it) {
          this->assign_unknown(this->_lit_factory.get(*it));
        }
      }
    }

    void process_intrinsic_call(ar::CallBase* s, ar::Intrinsic::ID id) {
      switch (id) {
        case ar::Intrinsic::MemoryCopy:
        case ar::Intrinsic::MemoryMove: {
          this->process_mem_copy(s);
        } break;
        case ar::Intrinsic::MemorySet: {
          this->process_mem_set(s);
        } break;
        case ar::Intrinsic::VarArgStart:
        case ar::Intrinsic::VarArgEnd:
        case ar::Intrinsic::VarArgGet:
        case ar::Intrinsic::VarArgCopy: {
          // The variable arguments come from the caller, through a memory
          // the system does not see
          this->process_unknown_call(s);
        } break;
        case ar::Intrinsic::StackSave: {
          this->assign_unknown_call_result(s);
        } break;
        case ar::Intrinsic::StackRestore:
        case ar::Intrinsic::LifetimeStart:
        case ar::Intrinsic::LifetimeEnd:
        case ar::Intrinsic::EhTypeidFor:
        case ar::Intrinsic::Trap:
          break; // do nothing
        // <ikos/analyzer/intrinsic.h>
        case ar::Intrinsic::IkosAssert:
        case ar::Intrinsic::IkosAssume:
        case ar::Intrinsic::IkosNonDet:
        case ar::Intrinsic::IkosCounterInit:
        case ar::Intrinsic::IkosCounterIncr:
        case ar::Intrinsic::IkosCheckMemAccess:
        case ar::Intrinsic::IkosCheckStringAccess:
        case ar::Intrinsic::IkosAssumeMemSize:
          break; // do nothing
        case ar::Intrinsic::IkosForgetMemory:
        case ar::Intrinsic::IkosAbstractMemory: {
          // The memory now holds unknown values
          this->mem_write_unknown(s->argument(0));
        } break;
        case ar::Intrinsic::IkosWatchMemory:
        case ar::Intrinsic::IkosPartitioningVar:
        case ar::Intrinsic::IkosPartitioningJoin:
        case ar::Intrinsic::IkosPartitioningDisable:
        case ar::Intrinsic::IkosPrintInvariant:
        case ar::Intrinsic::IkosPrintValues:
          break; // do nothing
        // <stdlib.h>
        case ar::Intrinsic::LibcMalloc:
        case ar::Intrinsic::LibcCalloc:
        case ar::Intrinsic::LibcValloc:
        case ar::Intrinsic::LibcAlignedAlloc: {
          this->process_dyn_alloc(s);
        } break;
        case ar::Intrinsic::LibcRealloc: {
          this->process_dyn_alloc(s);
          // The new block holds the pointers of the old block
          if (s->has_result()) {
            const ScalarLit& lhs = this->_lit_factory.get_scalar(s->result());
            const ScalarLit& ptr =
                this->_lit_factory.get_scalar(s->argument(0));
            if (lhs.is_pointer_var() && ptr.is_pointer_var()) {
              this->mem_copy(lhs.var(), ptr.var());
            }
          }
        } break;
        case ar::Intrinsic::LibcFree:
        case ar::Intrinsic::LibcAbs:
        case ar::Intrinsic::LibcRand:
        case ar::Intrinsic::LibcSrand:
        case ar::Intrinsic::LibcExit:
        case ar::Intrinsic::LibcAbort:
          break; // do nothing
        case ar::Intrinsic::LibcPthreadCreate: {
          this->process_pthread_create(s);
        } break;
        case ar::Intrinsic::LibcPthreadJoin: {
          // pthread_join(thread, retval) writes the value the thread
          // returned in `*retval`
          if (s->num_arguments() >= 2) {
            this->mem_write_unknown(s->argument(1));
          }
        } break;
        case ar::Intrinsic::LibcPthreadMutexLock:
        case ar::Intrinsic::LibcPthreadMutexUnlock:
          break; // do nothing
        // <errno.h>
        case ar::Intrinsic::LibcErrnoLocation: {
          this->process_errno_location(s);
        } break;
        // <fcntl.h>
        case ar::Intrinsic::LibcOpen:
          break; // do nothing
        // <unistd.h>
        case ar::Intrinsic::LibcClose:
        case ar::Intrinsic::LibcWrite:
          break; // do nothing
        case ar::Intrinsic::LibcRead: {
          // read(fd, buf, count) writes unknown bytes in `buf`
          this->mem_write_unknown(s->argument(1));
        } break;
        // <stdio.h>
        case ar::Intrinsic::LibcGets:
        case ar::Intrinsic::LibcFgets: {
          // The buffer holds unknown bytes
          this->mem_write_unknown(s->argument(0));
          this->assign_call_result(s, s->argument(0));
        } break;
        case ar::Intrinsic::LibcGetc:
        case ar::Intrinsic::LibcFgetc:
        case ar::Intrinsic::LibcGetchar:
        case ar::Intrinsic::LibcPuts:
        case ar::Intrinsic::LibcFputs:
        case ar::Intrinsic::LibcPutc:
        case ar::Intrinsic::LibcFputc:
        case ar::Intrinsic::LibcPrintf:
        case ar::Intrinsic::LibcFprintf:
          break; // do nothing
        case ar::Intrinsic::LibcSprintf:
        case ar::Intrinsic::LibcSnprintf: {
          // The buffer holds unknown bytes
          this->mem_write_unknown(s->argument(0));
        } break;
        case ar::Intrinsic::LibcScanf:
        case ar::Intrinsic::LibcFscanf:
        case ar::Intrinsic::LibcSscanf: {
          // The pointer arguments are written with unknown values
          for (auto it = s->arg_begin(), et = s->arg_end(); it != et; ++it) {
            this->mem_write_unknown(*it);
          }
        } break;
        case ar::Intrinsic::LibcFopen: {
          this->process_dyn_alloc(s);
        } break;
        case ar::Intrinsic::LibcFclose:
        case ar::Intrinsic::LibcFflush:
          break; // do nothing
        // <string.h>
        case ar::Intrinsic::LibcStrlen:
        case ar::Intrinsic::LibcStrnlen:
          break; // do nothing
        case ar::Intrinsic::LibcStrcpy:
        case ar::Intrinsic::LibcStrncpy:
        case ar::Intrinsic::LibcStrcat:
        case ar::Intrinsic::LibcStrncat: {
          // The destination holds unknown bytes
          this->mem_write_unknown(s->argument(0));
          this->assign_call_result(s, s->argument(0));
        } break;
        case ar::Intrinsic::LibcStrcmp:
        case ar::Intrinsic::LibcStrncmp:
          break; // do nothing
        case ar::Intrinsic::LibcStrstr:
        case ar::Intrinsic::LibcStrchr: {
          this->process_string_search(s);
        } break;
        case ar::Intrinsic::LibcStrdup:
        case ar::Intrinsic::LibcStrndup: {
          this->process_dyn_alloc(s);
          // The new block holds unknown bytes
          if (s->has_result()) {
            this->mem_write_unknown(s->result());
          }
        } break;
        case ar::Intrinsic::LibcStrcpyCheck: {
          this->mem_write_unknown(s->argument(0));
          this->assign_call_result(s, s->argument(0));
        } break;
        case ar::Intrinsic::LibcMemoryCopyCheck:
        case ar::Intrinsic::LibcMemoryMoveCheck: {
          this->process_mem_copy(s);
          this->assign_call_result(s, s->argument(0));
        } break;
        case ar::Intrinsic::LibcMemorySetCheck: {
          this->process_mem_set(s);
          this->assign_call_result(s, s->argument(0));
        } break;
        case ar::Intrinsic::LibcStrcatCheck: {
          this->mem_write_unknown(s->argument(0));
          this->assign_call_result(s, s->argument(0));
        } break;
        case ar::Intrinsic::LibcppNew:
        case ar::Intrinsic::LibcppNewArray: {
          this->process_dyn_alloc(s);
        } break;
        case ar::Intrinsic::LibcppDelete:
        case ar::Intrinsic::LibcppDeleteArray:
          break; // do nothing
        case ar::Intrinsic::LibcppCoroAlloc: {
          // a coroutine frame allocation is a dynamic allocation (its
          // signature is malloc's), as the execution engine already reads it
          this->process_dyn_alloc(s);
        } break;
        case ar::Intrinsic::LibcppCoroFree:
          break; // do nothing (a free, as delete)
        case ar::Intrinsic::LibcppAllocateException: {
          this->process_dyn_alloc(s);
        } break;
        case ar::Intrinsic::LibcppFreeException:
        case ar::Intrinsic::LibcppThrow:
          break; // do nothing
        case ar::Intrinsic::LibcppBeginCatch: {
          this->assign_call_result(s, s->argument(0));
        } break;
        case ar::Intrinsic::LibcppEndCatch:
          break; // do nothing
        default: {
          ikos_unreachable("unreachable");
        } break;
      }
    }

    void process_mem_copy(ar::CallBase* s) {
      const ScalarLit& dest = this->_lit_factory.get_scalar(s->argument(0));
      const ScalarLit& src = this->_lit_factory.get_scalar(s->argument(1));

      if (!src.is_pointer_var() || !dest.is_pointer_var()) {
        return;
      }

      this->mem_copy(dest.var(), src.var());
    }

    void process_mem_set(ar::CallBase* s) {
      // memset(dest, value, size): a pointer read from `dest` afterwards is
      // made of the byte `value`. Zero gives a null pointer, which needs no
      // constraint. Any other byte gives a pointer the system does not know.
      const ScalarLit& value = this->_lit_factory.get_scalar(s->argument(1));

      if (value.is_machine_int() && value.machine_int().is_zero()) {
        return;
      }

      this->mem_write_unknown(s->argument(0));
    }

    void process_dyn_alloc(ar::CallBase* s) {
      if (!s->has_result()) {
        return;
      }

      // This analysis is context insensitive
      CallContext* context = _ctx.call_context_factory->get_empty();
      MemoryLocation* dyn_addr = _ctx.mem_factory->get_dyn_alloc(s, context);
      Variable* var = _ctx.var_factory->get_internal(s->result());
      this->_csts.add(AssignCst::create(var, AddrOp::create(dyn_addr, zero())));
    }

    void process_pthread_create(ar::CallBase* s) {
      // pthread_create(thread, attr, start_routine, arg)
      if (s->num_arguments() < 4)
        return;
      ar::Value* start_routine = s->argument(2);
      ar::Value* arg = s->argument(3);

      std::vector< MemoryLocation* > callees;

      if (auto ptr = dyn_cast< ar::InternalVariable >(start_routine)) {
        Variable* ptr_var = _ctx.var_factory->get_internal(ptr);
        if (this->_function_pointer) {
          PointsToSet points_to =
              this->_function_pointer->get(ptr_var).points_to();
          if (!points_to.is_top() && !points_to.is_bottom()) {
            std::copy(points_to.begin(),
                      points_to.end(),
                      std::back_inserter(callees));
          }
        }
      } else if (auto cst =
                     dyn_cast< ar::FunctionPointerConstant >(start_routine)) {
        callees.push_back(_ctx.mem_factory->get_function(cst->function()));
      }

      for (MemoryLocation* mem : callees) {
        if (!isa< FunctionMemoryLocation >(mem))
          continue;
        ar::Function* fun = cast< FunctionMemoryLocation >(mem)->function();

        if (fun->is_declaration())
          continue;
        if (fun->num_parameters() != 1)
          continue;

        // Assign the passed arg to the callee's parameter
        this->assign(this->_lit_factory.get(*fun->param_begin()),
                     this->_lit_factory.get(arg));
      }
    }

    void assign_call_result(ar::CallBase* s, ar::Value* operand) {
      if (!s->has_result()) {
        return;
      }

      this->assign(this->_lit_factory.get(s->result()),
                   this->_lit_factory.get(operand));
    }

    void process_string_search(ar::CallBase* s) {
      if (!s->has_result()) {
        return;
      }

      const ScalarLit& lhs = this->_lit_factory.get_scalar(s->result());
      const ScalarLit& ptr = this->_lit_factory.get_scalar(s->argument(0));

      if (!lhs.is_pointer_var() || !ptr.is_pointer_var()) {
        return;
      }

      auto top = MachineIntInterval::top(this->_data_layout.pointers.bit_width,
                                         Unsigned);
      this->_csts.add(
          AssignCst::create(lhs.var(), VarOp::create(ptr.var(), top)));
    }

    void process_errno_location(ar::CallBase* s) {
      if (!s->has_result()) {
        return;
      }

      MemoryLocation* addr = _ctx.mem_factory->get_libc_errno();
      Variable* var = _ctx.var_factory->get_internal(s->result());
      this->_csts.add(AssignCst::create(var, AddrOp::create(addr, zero())));
    }

    void process_intern_call(ar::CallBase* s, ar::Function* fun) {
      // Handle parameters
      auto param_it = fun->param_begin();
      auto param_et = fun->param_end();
      auto arg_it = s->arg_begin();
      auto arg_et = s->arg_end();
      for (; param_it != param_et && arg_it != arg_et; ++param_it, ++arg_it) {
        this->assign(this->_lit_factory.get(*param_it),
                     this->_lit_factory.get(*arg_it));
      }

      // Handle result
      if (!s->has_result()) {
        return;
      }

      Variable* ret_var = _ctx.var_factory->get_return(fun);
      const Literal& lhs = this->_lit_factory.get(s->result());

      if (lhs.is_scalar()) {
        if (lhs.scalar().is_pointer_var()) {
          this->_csts.add(AssignCst::create(lhs.scalar().var(),
                                            VarOp::create(ret_var, zero())));
        }
      } else if (lhs.is_aggregate()) {
        Variable* lhs_ptr = this->aggregate_pointer(lhs.aggregate());
        this->_csts.add(
            AssignCst::create(ret_var, VarOp::create(lhs_ptr, zero())));
      } else {
        ikos_unreachable("unreachable");
      }
    }

  }; // end class BasicBlockVisitor

  /// @}

}; // end class PointerConstraintsGenerator

} // end namespace analyzer
} // end namespace ikos
