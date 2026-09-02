# Overview of the source code

NIKOS is a static analyzer for C and C++ programs based on abstract
interpretation, forked from [IKOS](https://github.com/NASA-SW-VnV/ikos) and
ported to LLVM 20. This document describes the layout of the repository and
the architecture of the analyzer.

## Repository layout

| Path | Contents |
|---|---|
| `core/` | Abstract interpretation library (header-only): abstract domains, fixpoint iterators, numbers. Unit tests in `core/test/unit/`. |
| `ar/` | The Abstract Representation (AR), the intermediate language of the analyses: data structures, type verifier, text format and transformation passes. |
| `frontend/llvm/` | LLVM to AR translation: the `ikos-pp` preprocessor, the `ikos-import` tool and the `libikos-llvm-to-ar` library. Regression tests in `frontend/llvm/test/regression/`. |
| `analyzer/` | The `ikos-analyzer` engine (value analysis, checkers, output database), the `ikos` python package and the wrapper scripts. Regression tests in `analyzer/test/regression/`. |
| `cmake/` | CMake find modules for LLVM, Clang, Boost, GMP, MPFR, PPL, APRON, SQLite3 and TBB. |
| `profiles/` | Taint analysis profiles, installed in `share/ikos/profiles/`. |
| `examples/` | Example programs. |
| `packaging/` | Debian, RPM and Flatpak recipes. |
| `docker/`, `Dockerfile` | Docker image; see [DOCKER.md](DOCKER.md). |
| `script/` | Development scripts (`regen_checks.py`, `run-clang-format`, `run-clang-tidy`) and `install.sh`, which installs a release on Ubuntu 24.04. |
| `doc/` | Documentation. |
| `.github/workflows/` | Continuous integration: Linux and macOS builds, tests, and the packaging of tagged releases. |

The root `CMakeLists.txt` declares the project version, requires C++17, and
adds the four sub-projects in dependency order: `core`, `ar`, `frontend/llvm`
and `analyzer`. The `check` target builds and runs the tests; the `doc` target
generates the Doxygen documentation.

## Architecture

```
  C / C++ sources
        │  clang -c -emit-llvm -g
        ▼
  LLVM bitcode
        │  ikos-pp: lowering and optimization passes
        ▼
  preprocessed bitcode
        │  ikos-analyzer
        │    ├─ libikos-llvm-to-ar: translation to AR
        │    ├─ value analysis: invariants at every statement
        │    └─ checkers: one check per statement and property
        ▼
  SQLite database
        │  ikos-report, ikos-view
        ▼
  text, JSON, SARIF, CSV or JUnit report; HTML interface
```

The `ikos` driver runs this pipeline on source files, `ikos-scan` wraps a
build system to analyze a whole project, and `ikos-import` prints the AR of a
bitcode file for debugging.

### core

`core/include/ikos/core/` is a header-only library:

- `domain/`: the abstract domains. `numeric/` contains intervals, congruences,
  gauges, difference-bound matrices and the APRON adapter; `machine_int/` the
  machine integer domains built on the numeric ones; `pointer/`, `nullity/`,
  `uninitialized/`, `lifetime/`, `memory/`, `scalar/`, `exception/` and
  `taint/` the domains of the other properties; `lockset.hpp` the domain of
  the concurrency checker. `domain_product.hpp` and `separate_domain.hpp` are
  generic combinators.
- `fixpoint/`: fixpoint iterators based on weak topological orderings, with
  widening and narrowing.
- `number/`: arbitrary precision integers and rationals (GMP), machine
  integers.
- `value/`: the abstract values (intervals, congruences, ...) handled by the
  domains.
- `adt/`, `semantic/`, `support/`: containers, the interface expected from the
  program representation, and utilities.

### ar

The Abstract Representation is a typed intermediate language organized in
bundles, functions, basic blocks and statements, with explicit memory
operations.

- `semantic/`: the data structures, the types and values, and the intrinsics
  (`intrinsic.cpp` declares the library functions known to the analyzer).
- `verify/`: the type checker run after the import.
- `format/`: the text format printed by `ikos-import`.
- `pass/`: transformation passes on the AR.

### frontend/llvm

- `src/ikos_pp.cpp`: `ikos-pp` runs the LLVM passes required by the import
  (lowering of switches, atomics, constant expressions, selects, ...) and,
  with `-opt=basic` or `-opt=aggressive`, optimization passes. The legacy pass
  manager is used for the passes that still have creators in LLVM 20, the new
  pass manager for the others.
- `src/pass/`: the passes of NIKOS: `LowerCstExpr`, `LowerSelect`,
  `LowerCppAllocationVariants` (sized and aligned `operator new` and
  `operator delete` to the basic variants), `MarkInternalInline`,
  `NameValues`, `RemovePrintfCalls`, `RemoveUnreachableBlocks`, and the
  modeling of `std::thread` for the concurrency checker
  (`model_std_thread.cpp`).
- `src/import/`: the translation to AR, built as `libikos-llvm-to-ar`.
  `importer.cpp` drives it; `bundle.cpp` translates the global variables,
  functions, global constructors and aliases; `function.cpp` the
  instructions; `type.cpp` the types, recovering the element types of
  pointers and the layout of structures from the debug information since LLVM
  pointers are opaque; `constant.cpp` the constants;
  `library_function.cpp` the signatures of the known library functions.
- `src/ikos_import.cpp`: the `ikos-import` tool.
- `test/regression/import/`: LLVM assembly files with FileCheck directives,
  for three optimization levels; `test/regression/pass/`: tests of the passes.
  `script/regen_checks.py` regenerates the FileCheck directives from the
  output of `ikos-import`; see [LLVM20_AR_CHANGES.md](LLVM20_AR_CHANGES.md).

### analyzer

- `src/analysis/`: the value analysis. `value/abstract_domain.cpp` builds the
  abstract domain selected with `-d`, `value/machine_int_domain/` has one
  file per domain, `value/interprocedural/` and `value/intraprocedural/`
  contain the fixpoint computations (the interprocedural analysis has a
  sequential and a concurrent inliner), `pointer/` the pointer analysis. The
  transfer functions of the statements are in
  `include/ikos/analyzer/analysis/execution_engine/numerical.hpp`.
- `src/checker/`: one file per checker (see the table of the README):
  `assert_prover`, `buffer_overflow`, `dead_code`, `debug`,
  `division_by_zero`, `double_free`, `function_call`, `memory_watch`,
  `null_dereference`, `pointer_alignment`, `pointer_compare`,
  `pointer_overflow`, `shift_count`, `signed_int_overflow`,
  `unsigned_int_overflow`, `soundness`, `uninitialized_variable`, and the
  checkers added by NIKOS: `concurrency`, `taint` (with `taint_config.cpp`
  for the JSON configuration), `uaf` (use after free) and `move_semantics`
  (use after move).
- `src/database/`: the SQLite output database.
- `src/ikos_analyzer.cpp`: the command line of `ikos-analyzer`.
- `python/ikos/`: the `ikos` python package. `analyzer.py` implements the
  `ikos` driver, `scan.py` `ikos-scan`, `report.py` `ikos-report` (text,
  JSON, SARIF, CSV and JUnit output), `view.py` `ikos-view` (web interface,
  with `http.py`), `serve.py` `ikos-serve` (an HTTP API that requires the
  optional `fastapi` and `uvicorn` packages), `bridge.py` `nikos-bridge`
  (summary of a SARIF report); `output_db.py` reads the database, `enums.py`
  mirrors the check kinds and statuses of the C++ code, `args.py` declares the
  analyses and domains, and `settings.py.in` receives the paths and versions
  from CMake.
- `script/`: the wrapper scripts installed in `bin/`, which run the python
  package in the virtual environment created at install time by
  `install_python_venv.cmake.in` (relocated with `relocate_venv.py` when
  `DESTDIR` is used).
- `taint_config.json`: the default taint configuration, installed in
  `share/ikos/`.
- `test/regression/`: one directory per checker with a `runtest` script
  (built on `libruntest.py`) and test programs whose expected results are
  written in comments.

## Abstract domains

The abstract domain of the value analysis is selected with `-d`.

| Option | Domain |
|---|---|
| `interval` | intervals (default) |
| `congruence` | congruences |
| `interval-congruence` | reduced product of intervals and congruences |
| `dbm` | difference-bound matrices |
| `var-pack-dbm` | difference-bound matrices with variable packing |
| `var-pack-dbm-congruence` | reduced product of the previous domain and congruences |
| `gauge` | gauges |
| `gauge-interval-congruence` | reduced product of gauges, intervals and congruences |

When NIKOS is built with `-DAPRON_ROOT`, the APRON domains `apron-interval`,
`apron-octagon`, `apron-polka-polyhedra`, `apron-polka-linear-equalities`,
`apron-ppl-polyhedra`, `apron-ppl-linear-congruences` and
`apron-pkgrid-polyhedra-lin-cong` are available, as well as their variable
packing variants prefixed with `var-pack-`. `cmake/FindAPRON.cmake` locates
the APRON installation. APRON is not thread-safe: do not combine its domains
with `-j`.

## Further reading

- [USAGE.md](USAGE.md): user guide of the tools.
- [LLVM20_AR_CHANGES.md](LLVM20_AR_CHANGES.md): effects of the LLVM 20 port on
  the AR and the importer tests.
- [CODING_STANDARDS.md](CODING_STANDARDS.md): C++ conventions.
- [install/](install/): installation guides for Ubuntu 22.04 and 24.04, and
  the APRON build guide.
