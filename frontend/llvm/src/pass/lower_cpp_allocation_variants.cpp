/*******************************************************************************
 *
 * \file
 * \brief Implementation of the LowerCppAllocationVariantsPass
 *
 * Author: Alternative Intelligence (NIKOS)
 *
 * Contact: https://github.com/alternative-intelligence-cp/nikos
 *
 ******************************************************************************/

#include <llvm/ADT/SmallVector.h>
#include <llvm/ADT/Statistic.h>
#include <llvm/ADT/StringRef.h>
#include <llvm/IR/Attributes.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/Pass.h>

#include <ikos/frontend/llvm/pass.hpp>

#define DEBUG_TYPE "lower-cpp-allocation-variants"

// NOLINTNEXTLINE(google-build-using-namespace)
using namespace llvm;

STATISTIC(NumLowered, "Number of C++ allocation calls lowered");

namespace {

/// \brief Return the name of the basic variant of a sized or aligned C++
/// allocation function, or an empty string
///
/// C++14 sized deallocation (enabled by default since clang 19) and C++17
/// aligned allocation add variants of `operator new` and `operator delete`
/// taking the size and/or the alignment as extra arguments. The analyzer only
/// models the basic variants, so the extra arguments are dropped.
static StringRef basic_variant(StringRef name) {
  // operator delete(void*, size_t)
  // operator delete(void*, align_val_t)
  // operator delete(void*, size_t, align_val_t)
  if (name == "_ZdlPvm" || name == "_ZdlPvy" || name == "_ZdlPvj" ||
      name == "_ZdlPvSt11align_val_t" || name == "_ZdlPvmSt11align_val_t" ||
      name == "_ZdlPvySt11align_val_t" || name == "_ZdlPvjSt11align_val_t") {
    return "_ZdlPv";
  }

  // operator delete[](void*, size_t)
  // operator delete[](void*, align_val_t)
  // operator delete[](void*, size_t, align_val_t)
  if (name == "_ZdaPvm" || name == "_ZdaPvy" || name == "_ZdaPvj" ||
      name == "_ZdaPvSt11align_val_t" || name == "_ZdaPvmSt11align_val_t" ||
      name == "_ZdaPvySt11align_val_t" || name == "_ZdaPvjSt11align_val_t") {
    return "_ZdaPv";
  }

  // operator new(size_t, align_val_t)
  if (name == "_ZnwmSt11align_val_t") {
    return "_Znwm";
  }
  if (name == "_ZnwySt11align_val_t") {
    return "_Znwy";
  }
  if (name == "_ZnwjSt11align_val_t") {
    return "_Znwj";
  }

  // operator new[](size_t, align_val_t)
  if (name == "_ZnamSt11align_val_t") {
    return "_Znam";
  }
  if (name == "_ZnaySt11align_val_t") {
    return "_Znay";
  }
  if (name == "_ZnajSt11align_val_t") {
    return "_Znaj";
  }

  return StringRef();
}

/// \brief Keep the attributes of the function and of its first parameter
static AttributeList first_param_attributes(LLVMContext& ctx,
                                            const AttributeList& attrs) {
  return AttributeList::get(ctx,
                            attrs.getFnAttrs(),
                            attrs.getRetAttrs(),
                            {attrs.getParamAttrs(0)});
}

struct LowerCppAllocationVariantsPass final : public ModulePass {
  static char ID; // Pass identification

  LowerCppAllocationVariantsPass() : ModulePass(ID) {}

  void getAnalysisUsage(AnalysisUsage&) const override {
    // All analyses are invalidated
  }

  bool runOnModule(Module& m) override {
    // Collect the declarations first, lowering adds functions to the module
    SmallVector< Function*, 4 > variants;
    for (Function& fun : m) {
      if (fun.isDeclaration() && !basic_variant(fun.getName()).empty()) {
        variants.push_back(&fun);
      }
    }

    bool changed = false;
    for (Function* variant : variants) {
      changed = this->lower(m, *variant) || changed;
    }
    return changed;
  }

  /// \brief Lower the calls to the given variant to calls to the basic variant
  bool lower(Module& m, Function& variant) {
    FunctionType* variant_type = variant.getFunctionType();
    if (variant_type->getNumParams() < 2 || variant_type->isVarArg()) {
      return false; // unexpected signature
    }

    // Find or declare the basic variant, keeping the first parameter
    FunctionType* basic_type =
        FunctionType::get(variant_type->getReturnType(),
                          {variant_type->getParamType(0)},
                          /*isVarArg=*/false);
    Function* basic = m.getFunction(basic_variant(variant.getName()));
    if (basic == nullptr) {
      basic = Function::Create(basic_type,
                               GlobalValue::ExternalLinkage,
                               basic_variant(variant.getName()),
                               m);
      basic->setAttributes(
          first_param_attributes(m.getContext(), variant.getAttributes()));
    } else if (basic->getFunctionType() != basic_type) {
      return false; // unexpected declaration of the basic variant
    }

    SmallVector< CallBase*, 8 > calls;
    for (User* user : variant.users()) {
      if (auto call = dyn_cast< CallBase >(user)) {
        if (call->getCalledOperand() == &variant) {
          calls.push_back(call);
        }
      }
    }

    for (CallBase* call : calls) {
      Value* arg = call->getArgOperand(0);
      CallBase* new_call = nullptr;
      if (auto invoke = dyn_cast< InvokeInst >(call)) {
        new_call = InvokeInst::Create(basic_type,
                                      basic,
                                      invoke->getNormalDest(),
                                      invoke->getUnwindDest(),
                                      {arg},
                                      "",
                                      invoke->getIterator());
      } else {
        new_call =
            CallInst::Create(basic_type, basic, {arg}, "", call->getIterator());
      }
      new_call->setCallingConv(call->getCallingConv());
      new_call->setAttributes(
          first_param_attributes(m.getContext(), call->getAttributes()));
      new_call->setDebugLoc(call->getDebugLoc());
      new_call->takeName(call);
      call->replaceAllUsesWith(new_call);
      call->eraseFromParent();
      ++NumLowered;
    }

    if (variant.use_empty()) {
      variant.eraseFromParent();
    }

    return !calls.empty();
  }

}; // end struct LowerCppAllocationVariantsPass

} // end anonymous namespace

char LowerCppAllocationVariantsPass::ID = 0;

INITIALIZE_PASS(LowerCppAllocationVariantsPass,
                "lower-cpp-allocation-variants",
                "Lower sized and aligned C++ allocation functions",
                false,
                false)

ModulePass* ikos::frontend::pass::create_lower_cpp_allocation_variants_pass() {
  return new LowerCppAllocationVariantsPass();
}
