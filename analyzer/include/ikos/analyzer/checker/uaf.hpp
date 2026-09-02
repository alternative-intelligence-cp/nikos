/*******************************************************************************
 *
 * \file
 * \brief Use-after-free checker
 *
 * Author: Alternative Intelligence (NIKOS)
 *
 * Contact: https://github.com/alternative-intelligence-cp/nikos
 *
 * Notices:
 *
 * Copyright (c) 2011-2024 United States Government as represented by the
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

#include <boost/optional.hpp>

#include <ikos/analyzer/checker/checker.hpp>

namespace ikos {
namespace analyzer {

/// \brief Use-after-free checker
///
/// This checker reports loads and stores through a pointer on a memory block
/// that was deallocated: a heap block released by free() or delete
/// (use-after-free), or a local variable of a function that returned
/// (use-after-return). It relies on the lifetime information of the value
/// analysis, which the buffer overflow checker also uses: this checker only
/// reports these two kinds of defects, so that they can be enabled alone.
///
/// Memory accesses performed by library functions (memcpy, strlen, ...) are
/// checked by the buffer overflow checker.
class UafChecker final : public Checker {
private:
  using PointsToSet = core::PointsToSet< MemoryLocation* >;

public:
  /// \brief Constructor
  explicit UafChecker(Context& ctx);

  /// \brief Get the checker name
  CheckerName name() const override;

  /// \brief Get the checker description
  const char* description() const override;

  /// \brief Check a statement
  void check(ar::Statement* stmt,
             const value::AbstractDomain& inv,
             CallContext* call_context) override;

private:
  /// \brief Check result
  struct CheckResult {
    CheckKind kind;
    Result result;
    JsonDict info;
  };

  /// \brief Check a memory access (load or store) through the given pointer
  ///
  /// \param stmt   The statement performing the access
  /// \param pointer The pointer value being dereferenced
  /// \param is_write True if this is a store, false for a load
  /// \param inv    Abstract domain state at this point
  ///
  /// Returns none if the access is not relevant for this checker.
  boost::optional< CheckResult > check_mem_access(
      ar::Statement* stmt,
      ar::Value* pointer,
      bool is_write,
      const value::AbstractDomain& inv);

  /// \brief Check whether accessing the given memory location is valid
  ///
  /// Returns:
  ///   Ok        — location is alive
  ///   Warning   — lifetime is unknown (possible UAF)
  ///   Error     — location is definitely deallocated (definite UAF)
  Result check_memory_location(ar::Statement* stmt,
                               ar::Value* pointer,
                               bool is_write,
                               const value::AbstractDomain& inv,
                               MemoryLocation* addr,
                               JsonDict& block_info);

  /// \brief Display a UAF check result, if display is requested
  std::optional< LogMessage > display_uaf_check(Result result,
                                                ar::Statement* stmt,
                                                ar::Value* pointer) const;

}; // end class UafChecker

} // end namespace analyzer
} // end namespace ikos
