// Regression test for memory::ValueDomain::mem_set (upstream IKOS #340/#342).
#ifdef NDEBUG
#undef NDEBUG
#endif

#include <map>
#include <string>

#define BOOST_TEST_MODULE test_memory_value_domain
#define BOOST_TEST_DYN_LINK
#include <boost/test/unit_test.hpp>

#include <ikos/core/domain/lifetime/separate_domain.hpp>
#include <ikos/core/domain/machine_int/interval.hpp>
#include <ikos/core/domain/memory/value.hpp>
#include <ikos/core/domain/nullity/separate_domain.hpp>
#include <ikos/core/domain/scalar/composite.hpp>
#include <ikos/core/domain/taint/separate_domain.hpp>
#include <ikos/core/domain/uninitialized/separate_domain.hpp>
#include <ikos/core/example/memory_factory.hpp>
#include <ikos/core/example/scalar/variable_factory.hpp>

using Int = ikos::core::MachineInt;
using ikos::core::Signed;
using ikos::core::Unsigned;
using VariableFactory = ikos::core::example::scalar::VariableFactory;
using VariableRef = VariableFactory::VariableRef;
using MemoryFactory = ikos::core::example::MemoryFactory;
using MemoryLocationRef = MemoryFactory::MemoryLocationRef;

struct DummyCellFactory {
  VariableFactory* vfac;
};

/// \brief A cell: the variable for the bytes `[offset, offset + size - 1]` of
/// a memory location
struct CellInfo {
  MemoryLocationRef base;
  Int offset;
  Int size;
};

/// \brief The cells created by the running test case, by variable
static std::map< VariableRef, CellInfo >& cell_table() {
  static std::map< VariableRef, CellInfo > table;
  return table;
}

namespace ikos {
namespace core {
namespace memory {

template <>
struct CellVariableTraits< VariableRef, MemoryLocationRef > {
  static bool is_cell(VariableRef v) { return cell_table().count(v) != 0; }
  static MemoryLocationRef base(VariableRef v) {
    return cell_table().at(v).base;
  }
  static const MachineInt& offset(VariableRef v) {
    return cell_table().at(v).offset;
  }
  static const MachineInt& size(VariableRef v) {
    return cell_table().at(v).size;
  }
};

template <>
struct CellFactoryTraits< VariableRef, MemoryLocationRef, DummyCellFactory > {
  static VariableRef cell(DummyCellFactory factory,
                          MemoryLocationRef base,
                          const MachineInt& offset,
                          const MachineInt& size,
                          Signedness sign) {
    for (const auto& entry : cell_table()) {
      if (entry.second.base == base && entry.second.offset == offset &&
          entry.second.size == size) {
        return entry.first;
      }
    }
    VariableRef v =
        factory.vfac->get_dynamic("cell" + std::to_string(cell_table().size()),
                                  size.to< uint64_t >() * 8,
                                  sign,
                                  64,
                                  Unsigned);
    cell_table().emplace(v, CellInfo{base, offset, size});
    return v;
  }
};

} // end namespace memory
} // end namespace core
} // end namespace ikos

using MachineIntDomain = ikos::core::machine_int::IntervalDomain< VariableRef >;
using NullityDomain = ikos::core::nullity::SeparateDomain< VariableRef >;
using UninitializedDomain =
    ikos::core::uninitialized::SeparateDomain< VariableRef >;
using TaintDomain = ikos::core::taint::SeparateDomain< VariableRef >;
using ScalarDomain = ikos::core::scalar::CompositeDomain< VariableRef,
                                                          MemoryLocationRef,
                                                          UninitializedDomain,
                                                          MachineIntDomain,
                                                          NullityDomain,
                                                          TaintDomain >;
using LifetimeDomain =
    ikos::core::lifetime::SeparateDomain< MemoryLocationRef >;
using Literal = ikos::core::Literal< VariableRef, MemoryLocationRef >;
using ValueDomain = ikos::core::memory::ValueDomain< VariableRef,
                                                     MemoryLocationRef,
                                                     DummyCellFactory,
                                                     ScalarDomain,
                                                     LifetimeDomain >;

BOOST_AUTO_TEST_CASE(mem_set_var_value_const_size) {
  VariableFactory vfac;
  MemoryFactory mfac;
  DummyCellFactory cfac{&vfac};

  VariableRef p = vfac.get_pointer("p", 64, Unsigned);
  VariableRef val = vfac.get_int("val", 8, Signed);
  MemoryLocationRef buf = mfac.get("buf");

  ValueDomain inv(cfac,
                  ScalarDomain(UninitializedDomain::top(),
                               MachineIntDomain::top(),
                               NullityDomain::top(),
                               TaintDomain::top()),
                  LifetimeDomain::top());
  inv.pointer_assign(p, buf, ikos::core::Nullity::non_null());
  inv.int_assign(val, Int(0, 8, Signed));

  // mem_set with a machine-int variable value and a constant size must not
  // hit ikos_unreachable("unexpected literal for value").
  inv.mem_set(p,
              Literal::machine_int_var(val),
              Literal::machine_int(Int(16, 64, Unsigned)));
  BOOST_CHECK(!inv.is_bottom());
}

// mem_set to zero with a size that may be zero: the call may write nothing,
// so that the memory may keep its content. Before, with a destination at
// offset zero, every cell of the memory location was set to zero.
BOOST_AUTO_TEST_CASE(mem_set_zero_size_may_be_zero) {
  cell_table().clear();

  VariableFactory vfac;
  MemoryFactory mfac;
  DummyCellFactory cfac{&vfac};

  VariableRef p = vfac.get_pointer("p", 64, Unsigned);
  VariableRef n = vfac.get_int("n", 64, Unsigned);
  VariableRef x = vfac.get_int("x", 8, Signed);
  MemoryLocationRef buf = mfac.get("buf");

  ValueDomain inv(cfac,
                  ScalarDomain(UninitializedDomain::top(),
                               MachineIntDomain::top(),
                               NullityDomain::top(),
                               TaintDomain::top()),
                  LifetimeDomain::top());

  inv.pointer_assign(p, buf, ikos::core::Nullity::non_null());

  // *p = 12
  inv.mem_write(p,
                Literal::machine_int(Int(12, 8, Signed)),
                Int(1, 64, Unsigned));

  // memset(p, 0, n) with n in [0, 1]
  inv.int_set(n,
              ikos::core::machine_int::Interval(Int(0, 64, Unsigned),
                                                Int(1, 64, Unsigned)));
  inv.mem_set(p,
              Literal::machine_int(Int(0, 8, Signed)),
              Literal::machine_int_var(n));

  // x = *p
  inv.mem_read(Literal::machine_int_var(x), p, Int(1, 64, Unsigned));

  BOOST_CHECK(!inv.is_bottom());
  BOOST_CHECK(inv.int_to_interval(x).contains(Int(12, 8, Signed)));
  BOOST_CHECK(inv.int_to_interval(x).contains(Int(0, 8, Signed)));
}

// mem_set to zero with a size that is not zero: the bytes that every
// possible size covers are zero afterwards.
BOOST_AUTO_TEST_CASE(mem_set_zero_size_not_zero) {
  cell_table().clear();

  VariableFactory vfac;
  MemoryFactory mfac;
  DummyCellFactory cfac{&vfac};

  VariableRef p = vfac.get_pointer("p", 64, Unsigned);
  VariableRef n = vfac.get_int("n", 64, Unsigned);
  VariableRef x = vfac.get_int("x", 8, Signed);
  MemoryLocationRef buf = mfac.get("buf");

  ValueDomain inv(cfac,
                  ScalarDomain(UninitializedDomain::top(),
                               MachineIntDomain::top(),
                               NullityDomain::top(),
                               TaintDomain::top()),
                  LifetimeDomain::top());

  inv.pointer_assign(p, buf, ikos::core::Nullity::non_null());

  // *p = 12
  inv.mem_write(p,
                Literal::machine_int(Int(12, 8, Signed)),
                Int(1, 64, Unsigned));

  // memset(p, 0, n) with n in [1, 2]
  inv.int_set(n,
              ikos::core::machine_int::Interval(Int(1, 64, Unsigned),
                                                Int(2, 64, Unsigned)));
  inv.mem_set(p,
              Literal::machine_int(Int(0, 8, Signed)),
              Literal::machine_int_var(n));

  // x = *p
  inv.mem_read(Literal::machine_int_var(x), p, Int(1, 64, Unsigned));

  BOOST_CHECK(!inv.is_bottom());
  BOOST_CHECK(inv.int_to_interval(x) ==
              ikos::core::machine_int::Interval(Int(0, 8, Signed)));
}

// Partial writes over a stored pointer (upstream IKOS #345): the
// pointed-to locations are kept but the offsets are forgotten, because
// the value read back may point anywhere in the same locations.
namespace {

struct StoredPointerFixture {
  VariableFactory vfac;
  MemoryFactory mfac;
  DummyCellFactory cfac{&vfac};

  // slot_ptr -> slot (holds the stored pointer), stored -> target + 0,
  // byte_ptr -> bytes (source of partial copies), loaded receives reads
  VariableRef slot_ptr = vfac.get_pointer("slot_ptr", 64, Unsigned);
  VariableRef slot2_ptr = vfac.get_pointer("slot2_ptr", 64, Unsigned);
  VariableRef stored = vfac.get_pointer("stored", 64, Unsigned);
  VariableRef byte_ptr = vfac.get_pointer("byte_ptr", 64, Unsigned);
  VariableRef loaded = vfac.get_pointer("loaded", 64, Unsigned);
  MemoryLocationRef slot = mfac.get("slot");
  MemoryLocationRef slot2 = mfac.get("slot2");
  MemoryLocationRef target = mfac.get("target");
  MemoryLocationRef bytes = mfac.get("bytes");

  ValueDomain inv{cfac,
                  ScalarDomain(UninitializedDomain::top(),
                               MachineIntDomain::top(),
                               NullityDomain::top(),
                               TaintDomain::top()),
                  LifetimeDomain::top()};

  StoredPointerFixture() {
    cell_table().clear();
    inv.pointer_assign(slot_ptr, slot, ikos::core::Nullity::non_null());
    inv.pointer_assign(slot2_ptr, slot2, ikos::core::Nullity::non_null());
    inv.pointer_assign(stored, target, ikos::core::Nullity::non_null());
    inv.pointer_assign(byte_ptr, bytes, ikos::core::Nullity::non_null());
    // *slot_ptr = stored (a whole-pointer store)
    inv.mem_write(slot_ptr,
                  Literal::pointer_var(stored),
                  Int(8, 64, Unsigned));
  }

  // loaded = *ptr, then check where loaded may point
  void load_from(VariableRef ptr) {
    inv.mem_read(Literal::pointer_var(loaded), ptr, Int(8, 64, Unsigned));
    BOOST_CHECK(!inv.is_bottom());
    BOOST_CHECK(inv.pointer_to_points_to(loaded).contains(target));
  }
};

} // end anonymous namespace

BOOST_FIXTURE_TEST_CASE(partial_byte_store_widens_pointer_offset,
                        StoredPointerFixture) {
  // ((unsigned char*)slot_ptr)[0] = 64
  inv.mem_write(slot_ptr,
                Literal::machine_int(Int(64, 8, Signed)),
                Int(1, 64, Unsigned));
  load_from(slot_ptr);
  BOOST_CHECK(inv.pointer_offset_to_interval(loaded).is_top());
}

BOOST_FIXTURE_TEST_CASE(partial_memcpy_widens_pointer_offset,
                        StoredPointerFixture) {
  // memcpy(slot_ptr, byte_ptr, 1)
  inv.mem_copy(slot_ptr,
               byte_ptr,
               Literal::machine_int(Int(1, 64, Unsigned)));
  load_from(slot_ptr);
  BOOST_CHECK(inv.pointer_offset_to_interval(loaded).is_top());
}

BOOST_FIXTURE_TEST_CASE(mem_set_widens_pointer_offset,
                        StoredPointerFixture) {
  // memset(slot_ptr, 0, 1)
  inv.mem_set(slot_ptr,
              Literal::machine_int(Int(0, 8, Signed)),
              Literal::machine_int(Int(1, 64, Unsigned)));
  load_from(slot_ptr);
  BOOST_CHECK(inv.pointer_offset_to_interval(loaded).is_top());
}

BOOST_FIXTURE_TEST_CASE(verbatim_memcpy_keeps_pointer_offset,
                        StoredPointerFixture) {
  // memcpy(slot2_ptr, slot_ptr, 8): a whole pointer, verbatim
  inv.mem_copy(slot2_ptr,
               slot_ptr,
               Literal::machine_int(Int(8, 64, Unsigned)));
  load_from(slot2_ptr);
  BOOST_CHECK(inv.pointer_offset_to_interval(loaded) ==
              ikos::core::machine_int::Interval(Int(0, 64, Unsigned)));
}
