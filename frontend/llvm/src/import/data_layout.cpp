/*******************************************************************************
 *
 * \file
 * \brief Translate LLVM data layout into AR data layout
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

#include <set>

#include <llvm/ADT/StringRef.h>

#include "data_layout.hpp"

namespace ikos {
namespace frontend {
namespace import {

static ar::DataLayoutInfo translate_data_layout_info(
    const llvm::DataLayout& data_layout, llvm::Type* type) {
  uint64_t bit_width = type->getPrimitiveSizeInBits();
  uint64_t abi_alignment = data_layout.getABITypeAlign(type).value();
  uint64_t pref_alignment = data_layout.getPrefTypeAlign(type).value();
  return {bit_width, abi_alignment, pref_alignment};
}

std::unique_ptr< ar::DataLayout > translate_data_layout(
    const llvm::DataLayout& llvm_data_layout, llvm::LLVMContext& ctx) {
  // Translate endianness
  ar::Endianness endianness =
      llvm_data_layout.isLittleEndian() ? ar::LittleEndian : ar::BigEndian;

  // Translate pointer size and alignments
  ar::DataLayoutInfo
      pointers(llvm_data_layout.getPointerSizeInBits(),
               llvm_data_layout.getPointerABIAlignment(0).value(),
               llvm_data_layout.getPointerPrefAlignment().value());

  // Create ar::DataLayout
  std::unique_ptr< ar::DataLayout > ar_data_layout =
      ar::DataLayout::create(endianness, pointers);

  // Set alignments of integers. Every width the target's layout may specify
  // is sampled, i128 included: for a width the table does not hold, AR's
  // find_alignment_info answers with the first larger entry, else the largest,
  // exactly LLVM's rule -- so the two agree for every width only if every
  // width LLVM specifies is in the table. Without 128 an `i128` under
  // `i128:128` was aligned to 8 here and to 16 by LLVM, and `{ i128, i1 }`
  // (the result of llvm.sadd.with.overflow.i128) was 24 bytes to AR against
  // LLVM's 32: the import refused the module ("llvm type and ar type alloc
  // size are different").
  std::set< unsigned > int_bit_widths{1, 8, 16, 32, 64, 128};
  llvm::StringRef dl_str = llvm_data_layout.getStringRepresentation();
  while (!dl_str.empty()) {
    auto split = dl_str.split('-');
    llvm::StringRef spec = split.first;
    dl_str = split.second;
    if (spec.starts_with("i")) {
      llvm::StringRef width_str = spec.drop_front(1).split(':').first;
      unsigned width = 0;
      if (!width_str.empty() && !width_str.getAsInteger(10, width) &&
          width >= llvm::IntegerType::MIN_INT_BITS &&
          width <= llvm::IntegerType::MAX_INT_BITS) {
        int_bit_widths.insert(width);
      }
    }
  }
  for (unsigned bit_width : int_bit_widths) {
    ar_data_layout->set_integer_alignment(
        translate_data_layout_info(llvm_data_layout,
                                   llvm::IntegerType::get(ctx, bit_width)));
  }

  // Set alignments of floating points
  ar_data_layout->set_float_alignment(
      translate_data_layout_info(llvm_data_layout, llvm::Type::getHalfTy(ctx)));
  ar_data_layout->set_float_alignment(
      translate_data_layout_info(llvm_data_layout,
                                 llvm::Type::getFloatTy(ctx)));
  ar_data_layout->set_float_alignment(
      translate_data_layout_info(llvm_data_layout,
                                 llvm::Type::getDoubleTy(ctx)));
  ar_data_layout->set_float_alignment(
      translate_data_layout_info(llvm_data_layout,
                                 llvm::Type::getX86_FP80Ty(ctx)));
  ar_data_layout->set_float_alignment(
      translate_data_layout_info(llvm_data_layout,
                                 llvm::Type::getFP128Ty(ctx)));
  ar_data_layout->set_float_alignment(
      translate_data_layout_info(llvm_data_layout,
                                 llvm::Type::getPPC_FP128Ty(ctx)));

  return ar_data_layout;
}

} // end namespace import
} // end namespace frontend
} // end namespace ikos
