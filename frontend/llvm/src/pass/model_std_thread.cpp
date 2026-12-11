/*******************************************************************************
 *
 * \file
 * \brief Implementation of the ModelStdThreadPass
 *
 * Author: Alternative Intelligence (NIKOS)
 *
 * Contact: https://github.com/alternative-intelligence-cp/nikos
 *
 ******************************************************************************/

#include <llvm/ADT/StringExtras.h>
#include <llvm/ADT/StringRef.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Module.h>
#include <llvm/Pass.h>

#include <ikos/frontend/llvm/pass.hpp>

#define DEBUG_TYPE "model-std-thread"

using namespace llvm;

namespace {

/// \brief Model std::thread pass
///
/// This pass intercepts calls to std::thread::_State_impl constructors, finds
/// the corresponding virtual _M_run method, and inserts a call to
/// __ikos_pthread_create_wrapper with the _M_run function and the state object.
/// \brief Return true if `name` is the libc++ std::__1::thread move
/// constructor, e.g. _ZNSt3__16threadC2EOS0_, or, with the ABI tag that
/// libc++ 20 puts on _LIBCPP_HIDE_FROM_ABI members,
/// _ZNSt3__16threadC2B8ne200100EOS0_
static bool is_libcxx_thread_move_ctor(StringRef name) {
  if (!name.consume_front("_ZNSt3__16threadC1") &&
      !name.consume_front("_ZNSt3__16threadC2")) {
    return false;
  }
  // Skip ABI tags: 'B' followed by a <source-name> (length, then characters)
  while (name.size() > 1 && name.front() == 'B' && isDigit(name[1])) {
    name = name.drop_front(1);
    unsigned len = 0;
    if (name.consumeInteger(10, len) || len == 0 || len > name.size()) {
      return false;
    }
    name = name.drop_front(len);
  }
  return name.starts_with("EOS");
}

struct ModelStdThreadPass final : public ModulePass {
  static char ID;

  ModelStdThreadPass() : ModulePass(ID) {}

  void getAnalysisUsage(AnalysisUsage&) const override {
    // All analyses are invalidated
  }

  bool runOnModule(Module& M) override {
    bool changed = false;

    // We will look for calls to the _State_impl constructor.
    // Example:
    // _ZNSt6thread11_State_implINS_8_InvokerISt5tupleIJZ1fvE3$_0EEEEEC2IJS3_EEEDpOT_

    // First, declare our wrapper if it's not already in the module
    // void __ikos_pthread_create_wrapper(void* run_fn, void* arg);
    Type* void_ptr_ty = PointerType::getUnqual(M.getContext());
    FunctionType* wrapper_ty =
        FunctionType::get(Type::getVoidTy(M.getContext()),
                          {void_ptr_ty, void_ptr_ty},
                          false);
    FunctionCallee wrapper_callee =
        M.getOrInsertFunction("__ikos_pthread_create_wrapper", wrapper_ty);

    for (Function& F : M) {
      if (F.isDeclaration())
        continue;

      std::vector< Instruction* > to_remove;
      for (auto it = inst_begin(F), et = inst_end(F); it != et; ++it) {
        Instruction* inst = &*it;
        if (auto* call = dyn_cast< CallBase >(inst)) {
          if (Function* callee = call->getCalledFunction()) {
            StringRef name = callee->getName();
            if (name.starts_with("_ZNSt6thread11_State_impl") &&
                (name.contains("EC1") || name.contains("EC2"))) {
              // Extract the class prefix
              size_t idx = name.find("EC1");
              if (idx == StringRef::npos) {
                idx = name.find("EC2");
              }

              if (idx != StringRef::npos) {
                StringRef prefix = name.substr(0, idx + 1);
                std::string run_fn_name = prefix.str() + "6_M_runEv";

                if (Function* run_fn = M.getFunction(run_fn_name)) {
                  // We found the thread entry function!
                  // Insert a call to __ikos_pthread_create_wrapper right after
                  // this instruction. The state pointer is the first argument
                  // (index 0) passed to the constructor.
                  Value* state_ptr = call->getArgOperand(0);

                  // Insert after the constructor call, or at the beginning of
                  // the normal destination of an invoke
                  IRBuilder<> builder(M.getContext());
                  if (auto* invoke = dyn_cast< InvokeInst >(call)) {
                    builder.SetInsertPoint(invoke->getNormalDest(),
                                           invoke->getNormalDest()
                                               ->getFirstInsertionPt());
                  } else {
                    builder.SetInsertPoint(call->getNextNode());
                  }
                  Value* casted_run_fn =
                      builder.CreateBitCast(run_fn, void_ptr_ty);
                  Value* casted_state_ptr =
                      builder.CreateBitCast(state_ptr, void_ptr_ty);

                  builder.CreateCall(wrapper_callee,
                                     {casted_run_fn, casted_state_ptr});
                  changed = true;
                }
              }
            } else if ((name.starts_with("_ZNSt6threadC1I") ||
                        name.starts_with("_ZNSt6threadC2I")) &&
                       call->arg_size() >= 2) {
              // libstdc++ std::thread::thread(F&& f, Args&&... args), a
              // template constructor (the move constructor is not a template).
              // Its body holds the _State_impl constructor handled above, but
              // the concurrency checker counts the threads of each function
              // separately, so the caller needs its own thread creation too.
              Value* state_ptr = call->getArgOperand(0);
              Value* start_fn = call->getArgOperand(1);

              IRBuilder<> builder(M.getContext());
              if (auto* invoke = dyn_cast< InvokeInst >(call)) {
                builder.SetInsertPoint(invoke->getNormalDest(),
                                       invoke->getNormalDest()
                                           ->getFirstInsertionPt());
              } else {
                builder.SetInsertPoint(call->getNextNode());
              }
              Value* casted_fn = builder.CreateBitCast(start_fn, void_ptr_ty);
              Value* casted_state =
                  builder.CreateBitCast(state_ptr, void_ptr_ty);
              builder.CreateCall(wrapper_callee, {casted_fn, casted_state});
              changed = true;
            } else if ((name.starts_with("_ZNSt3__16threadC1") ||
                        name.starts_with("_ZNSt3__16threadC2")) &&
                       !is_libcxx_thread_move_ctor(name) &&
                       call->arg_size() >= 2) {
              // libc++ std::__1::thread::thread(F&& f, Args&&... args).
              // The move constructor (second argument is a thread&&, not a
              // callable) is excluded above: it starts no new thread.
              Value* state_ptr = call->getArgOperand(0);
              Value* start_fn = call->getArgOperand(1);

              IRBuilder<> builder(M.getContext());
              if (auto* invoke = dyn_cast< InvokeInst >(call)) {
                builder.SetInsertPoint(invoke->getNormalDest(),
                                       invoke->getNormalDest()
                                           ->getFirstInsertionPt());
              } else {
                builder.SetInsertPoint(call->getNextNode());
              }
              Value* casted_fn = builder.CreateBitCast(start_fn, void_ptr_ty);
              Value* casted_state =
                  builder.CreateBitCast(state_ptr, void_ptr_ty);
              builder.CreateCall(wrapper_callee, {casted_fn, casted_state});
              changed = true;
            } else if (name == "pthread_once" || name == "__gthread_once") {
              // pthread_once(pthread_once_t *once_control, void
              // (*init_routine)(void)) We will replace the call to pthread_once
              // with a direct call to init_routine
              if (call->arg_size() >= 2) {
                Value* init_routine = call->getArgOperand(1);

                // init_routine has type void (*)(void)
                FunctionType* init_ty =
                    FunctionType::get(Type::getVoidTy(M.getContext()), false);
                IRBuilder<> builder(call);

                // Directly call the init_routine
                builder.CreateCall(init_ty, init_routine);

                // Since pthread_once returns int, we replace its result with 0
                // (success)
                call->replaceAllUsesWith(
                    ConstantInt::get(Type::getInt32Ty(M.getContext()), 0));

                // An invoke is a terminator: replace it by a branch to its
                // normal destination
                if (auto* invoke = dyn_cast< InvokeInst >(call)) {
                  invoke->getUnwindDest()->removePredecessor(
                      invoke->getParent());
                  BranchInst::Create(invoke->getNormalDest(), invoke);
                }

                // Remove the pthread_once call
                to_remove.push_back(call);
                changed = true;
              }
            }
          }
        }
      }

      for (Instruction* inst : to_remove) {
        inst->eraseFromParent();
      }
    }

    return changed;
  }
};

} // end anonymous namespace

char ModelStdThreadPass::ID = 0;

INITIALIZE_PASS(ModelStdThreadPass,
                "model-std-thread",
                "Model std::thread spawns",
                false,
                false)

llvm::ModulePass* ikos::frontend::pass::create_model_std_thread_pass() {
  return new ModelStdThreadPass();
}
