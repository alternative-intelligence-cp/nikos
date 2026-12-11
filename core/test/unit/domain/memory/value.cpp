// Regression test for memory::ValueDomain::mem_set (upstream IKOS #340/#342).
#ifdef NDEBUG
#undef NDEBUG
#endif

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

namespace ikos {
namespace core {
namespace memory {

template <>
struct CellVariableTraits< VariableRef, MemoryLocationRef > {
  static bool is_cell(VariableRef) { return false; }
  static MemoryLocationRef base(VariableRef) { return nullptr; }
  static const MachineInt& offset(VariableRef) {
    static MachineInt zero = MachineInt::zero(64, Unsigned);
    return zero;
  }
  static const MachineInt& size(VariableRef) {
    static MachineInt one(1, 64, Unsigned);
    return one;
  }
};

template <>
struct CellFactoryTraits< VariableRef, MemoryLocationRef, DummyCellFactory > {
  static VariableRef cell(DummyCellFactory factory,
                          MemoryLocationRef,
                          const MachineInt&,
                          const MachineInt&,
                          Signedness sign) {
    return factory.vfac->get_int("cell", 8, sign);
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
