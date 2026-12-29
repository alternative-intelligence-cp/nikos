# The LLVM 20 port and the Abstract Representation

This document describes how the port of the LLVM frontend from LLVM 14 to
LLVM 20 affects the Abstract Representation (AR) produced by `ikos-import`, and
how to maintain the `ikos-import` regression tests.

## Opaque pointers

Since LLVM 17, pointer types no longer carry the type of the object they point
to: `i32*`, `%struct.foo*` and `i8**` are all `ptr`. IKOS relied on typed
pointers to give every AR variable a precise type, with signedness recovered
from the debug information.

NIKOS recovers the pointee types as follows (see `frontend/llvm/src/import/`):

- **Debug information.** When a pointer has a debug type (`int*`, `foo_t*`,
  `Vector3<float>*`, ...), the importer reconstructs the LLVM type of the
  pointee from the debug type (basic types, enumerations, arrays, pointers,
  function types) or finds it in the module by name for structures and classes
  (`struct.foo`, `class.std::vector`, including anonymous `typedef struct`
  types named after their typedef, class templates named without their
  arguments, and the `.N` suffixes of multiple instantiations). The debug type is
  then matched against that LLVM type exactly as IKOS did.
- **Allocas** are typed from `llvm.dbg.declare`; a `llvm.dbg.value` on the
  address of an alloca describes another variable and is ignored. Variable
  length arrays are typed from the element type of their debug type.
- **Instructions** without debug information are typed from their uses and
  operands: the result of a `getelementptr` from the indexed element (or from
  the type of the base pointer when it is known), a loaded pointer from the
  pointee type of the pointer operand, a pointer bitcast from its operand, and
  stores and loads of scalars from the type of the value.
- **C++ layouts.** Empty bases and `[[no_unique_address]]` members that share
  their storage, classes whose LLVM type omits a wrapper level, pointers to
  members (`{ptr, adjustment}` pairs), and empty classes passed by value (which
  clang drops from the function signature) are handled when matching the debug
  information with the LLVM types.

When no information is available, the pointee is an AR *opaque* type and the
pointer prints as `opaque*`. This is the case for compiler-generated globals
without debug information (run-time type information, virtual tables,
`va_list` internals), for the exception structure of landing pads
(`{0: opaque*, 8: si32}`), and for values loaded through pointers whose type is
unknown. The AR type checker accepts loads, stores and casts involving opaque
types, and the analyses never rely on the size of an opaque type.

## Other differences with the LLVM 14 output

- **Fewer casts.** With typed pointers, clang emitted `bitcast` instructions
  between pointer types; they no longer exist, so the AR contains fewer
  `bitcast` statements. Conversely, the importer inserts a cast when a pointer
  is used with a type different from its own, for instance when clang elides
  the zero-offset `getelementptr` of the first field of a structure and stores
  an `i32` through a `struct*`.
- **Constant expressions.** LLVM 20 folds pointer casts and zero-offset
  `getelementptr` constant expressions, so global initializers print
  `bitcast @.str` where the LLVM 14 output had `ptrshift @.str, 4 * 0, 1 * 0`.
- **Sized deallocation.** clang 19 and later call `operator delete(void*,
  size_t)` by default; `ikos-pp` lowers these calls (and the aligned variants)
  to the basic `operator new`/`operator delete`, which the analyzer models.
- **Variable numbering.** Since the number of statements differs, the numbers
  of the AR variables (`%1`, `$2`, ...) differ from the LLVM 14 expectations.
- **Phi copies.** The phi nodes of a block are lowered as a parallel copy:
  an incoming value that is itself a phi variable of the same block is first
  copied to a fresh temporary, so swaps and rotations of loop-carried values
  keep their meaning.
- **getelementptr indices.** A sequential index is sign-extended (or
  truncated) to the signed pointer-index type, as LLVM defines it: the
  importer inserts a `bitcast`/`sext` before the `ptrshift` when the index
  does not already have that type.
- **freeze.** `freeze` of a defined value becomes an assignment; `freeze` of
  `poison`/`undef` becomes a call to the `ikos.nondet.*` intrinsic, since the
  result is an arbitrary but fixed value of the type.
- **Vector element indices.** `extractelement` and `insertelement` accept a
  non-constant index; the importer scales it by the element size (`umul`) to
  the byte offset the AR statements expect.

## Regression tests of ikos-import

The tests in `frontend/llvm/test/regression/import/{no,basic,aggressive}_optimization`
are LLVM 14 assembly files (LLVM 20 upgrades typed pointers on the fly) with
FileCheck directives describing the expected AR. The `runtest` script of each
directory runs them:

```bash
cd frontend/llvm/test/regression/import/no_optimization
bash runtest --ikos-import ../../../../../../build/frontend/llvm/ikos-import \
             --file-check /usr/lib/llvm-20/bin/FileCheck
```

After a deliberate change of the importer output, `script/regen_checks.py`
rewrites the CHECK lines of the failing tests from the actual output, keeping
the structure of the files:

```bash
python3 script/regen_checks.py --batch --failing-only \
  --ikos-import build/frontend/llvm/ikos-import \
  --file-check /usr/lib/llvm-20/bin/FileCheck \
  frontend/llvm/test/regression/import/no_optimization
```

The tools can also be given with the `IKOS_IMPORT` and `FILE_CHECK` environment
variables; `--diff` shows the changes and `--dry-run` does not write them.

The tool makes the tests agree with the current output; it does not check that
the output is correct. Review the resulting diff, and compare it with the LLVM 14
expectations in the upstream IKOS repository when in doubt: a new `opaque*`, a
lost signedness or a missing field type is a regression, not a legitimate
difference.
