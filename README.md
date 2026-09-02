# NIKOS

NIKOS is a static analyzer for C and C++ programs based on abstract
interpretation. It is a fork of [IKOS](https://github.com/NASA-SW-VnV/ikos),
developed by the NASA Ames Research Center, ported from LLVM 14 to LLVM 20 and
extended with additional checkers.

![Version](https://img.shields.io/badge/version-2.3.1.1-purple?style=flat-square)
![LLVM 20](https://img.shields.io/badge/LLVM-20-blue?style=flat-square&logo=llvm)
![C++17](https://img.shields.io/badge/C%2B%2B-17-blue?style=flat-square&logo=cplusplus)
![License: NOSA 1.3](https://img.shields.io/badge/License-NOSA%201.3-green?style=flat-square)

## Contents

- [Overview](#overview)
- [Checkers](#checkers)
- [Prerequisites](#prerequisites)
- [Building from source](#building-from-source)
- [APRON support](#apron-support)
- [Usage](#usage)
- [Library integration](#library-integration)
- [Installation packages](#installation-packages)
- [Tests](#tests)
- [Documentation](#documentation)
- [Contributing](#contributing)
- [License](#license)

## Overview

IKOS is pinned to LLVM 14. Newer LLVM releases removed typed pointers, replaced
the debug intrinsics by debug records and removed the legacy pass creators that
IKOS relied on. NIKOS builds against LLVM 20 and keeps the IKOS analyses intact:

- The LLVM to AR importer recovers the element types of pointers from the debug
  information (`ptr` alone does not carry them anymore), including anonymous
  `typedef struct` types, class templates and C++ member pointers. Only values
  without debug information, such as run-time type information and virtual
  tables, are typed as pointers to an opaque type.
- `ikos-pp` runs the LLVM passes through the legacy pass manager where the pass
  creators still exist, and through the new pass manager for the others.
- Sized and aligned variants of `operator new` and `operator delete`, which
  clang 19 and later emit by default, are lowered to the basic variants so that
  the memory checkers see them.
- The code base is C++17.

NIKOS adds four checkers to the IKOS set: taint analysis, a concurrency checker,
a use-after-free checker and a use-after-move checker (see below), and optional
support for the APRON numerical abstract domains.

The analysis pipeline is: `clang -emit-llvm` produces LLVM bitcode, `ikos-pp`
preprocesses it, and `ikos-analyzer` translates it to the Abstract
Representation (AR) and runs the analyses. Results are stored in an SQLite
database and rendered by `ikos-report` (text, JSON, SARIF, JUnit, CSV) or
`ikos-view` (HTML). The `ikos` driver runs the whole pipeline; `ikos-import`
prints the AR of a bitcode file for debugging.

## Checkers

| Checker | Option | Reports |
|---|---|---|
| Buffer Overflow Analysis | `boa` | out-of-bounds memory accesses, use after free and use after return |
| Division by Zero Analysis | `dbz` | integer divisions by zero |
| Null Pointer Dereference Analysis | `nullity` | null pointer dereferences |
| Assertion Prover | `prover` | violated `__ikos_assert()` conditions |
| Unaligned Pointer Analysis | `upa` | misaligned memory accesses |
| Uninitialized Variable Analysis | `uva` | reads of uninitialized variables |
| Signed Integer Overflow Analysis | `sio` | signed integer overflows |
| Unsigned Integer Overflow Analysis | `uio` | unsigned integer wrap-around |
| Shift Count Analysis | `shc` | invalid shift amounts |
| Pointer Overflow Analysis | `poa` | pointer arithmetic overflows |
| Pointer Comparison Analysis | `pcmp` | comparisons of pointers to different objects |
| Soundness Analysis | `sound` | constructs that make the analysis unsound |
| Function Call Analysis | `fca` | calls through function pointers of the wrong type |
| Dead Code Analysis | `dca` | unreachable statements |
| Double Free Analysis | `dfa` | double and invalid frees |
| Debugger | `dbg` | output of `__ikos_print_values()` and `__ikos_print_invariant()` |
| Memory Watcher | `watch` | writes to a memory location given by `__ikos_watch_mem()` |
| Concurrency Analysis | `concurrency` | accesses to shared memory without a held mutex, mutexes acquired twice |
| Taint Analysis | `taint` | untrusted data reaching sensitive functions (command injection, path traversal, format string, SQL injection) |
| Use-After-Free Analysis | `uaf` | use after free and use after return, as a dedicated checker |
| Use-After-Move Analysis | `uam` | dereferences of a moved-from object, such as a `std::unique_ptr` |

The `ikos` driver runs `boa dbz nullity prover uva sio shc pcmp sound fca dca dfa
dbg` by default; the others are enabled with `-a`. The taint analysis reads its
sources, sinks and sanitizers from a JSON configuration (`share/ikos/taint_config.json`
and the profiles in `share/ikos/profiles/`). The concurrency checker is an
intraprocedural lockset analysis and reports warnings; see
[doc/USAGE.md](doc/USAGE.md) for the precise semantics and limitations of each
checker.

## Prerequisites

| Dependency | Version |
|---|---|
| LLVM and Clang | 20.x |
| CMake | 3.14 or later |
| C++17 compiler | GCC 9 or later, Clang 10 or later |
| Boost | 1.55 or later |
| GMP | 6.1 or later |
| SQLite3 | 3.27 or later |
| TBB | 2 or later |
| zlib, zstd, libedit | system packages, required by the LLVM libraries |
| nlohmann_json | 3.2.0 or later (downloaded with FetchContent when missing) |
| Python | 3 with the `venv` module; `make install` runs `pip install` in a virtual environment |
| MPFR, PPL, APRON | optional, for the APRON abstract domains |

## Building from source

Tested on Ubuntu 22.04 and 24.04. Ubuntu 24.04 ships LLVM 18, so LLVM 20 comes
from [apt.llvm.org](https://apt.llvm.org) (replace `noble` by `jammy` on Ubuntu
22.04):

```bash
wget -qO- https://apt.llvm.org/llvm-snapshot.gpg.key | sudo gpg --dearmor -o /usr/share/keyrings/llvm-archive-keyring.gpg
echo "deb [signed-by=/usr/share/keyrings/llvm-archive-keyring.gpg] http://apt.llvm.org/noble/ llvm-toolchain-noble-20 main" | sudo tee /etc/apt/sources.list.d/llvm-20.list
sudo apt-get update
sudo apt-get install -y cmake g++ libboost-dev libboost-filesystem-dev \
  libboost-thread-dev libboost-test-dev libgmp-dev libsqlite3-dev libtbb-dev \
  libedit-dev zlib1g-dev libzstd-dev nlohmann-json3-dev python3 python3-venv \
  python3-pip \
  llvm-20 llvm-20-dev llvm-20-tools clang-20
```

```bash
git clone https://github.com/alternative-intelligence-cp/nikos.git
cd nikos
mkdir build && cd build
cmake -DCMAKE_INSTALL_PREFIX=/path/to/nikos-install \
      -DLLVM_CONFIG_EXECUTABLE=/usr/lib/llvm-20/bin/llvm-config ..
make -j$(nproc)
make install
```

The install tree contains `bin/` (the tools), `include/` and `lib/` (the
libraries), `libexec/` (the Python virtual environment of the drivers) and
`share/ikos/` (the taint configuration). Step-by-step guides:
[doc/install/UBUNTU_22.04.md](doc/install/UBUNTU_22.04.md) and
[doc/install/UBUNTU_24.04.md](doc/install/UBUNTU_24.04.md).

## APRON support

[APRON](https://github.com/antoinemine/apron) is a library of numerical
abstract domains. When NIKOS is built with `-DAPRON_ROOT=/path/to/apron`, the
following domains become available with `-d`:

| Option | Domain |
|---|---|
| `apron-interval` | intervals |
| `apron-octagon` | octagons |
| `apron-polka-polyhedra` | convex polyhedra (Polka) |
| `apron-polka-linear-equalities` | linear equalities (Polka) |
| `apron-ppl-polyhedra` | convex polyhedra (PPL) |
| `apron-ppl-linear-congruences` | linear congruences (PPL) |
| `apron-pkgrid-polyhedra-lin-cong` | product of polyhedra and linear congruences |
| `var-pack-apron-*` | the same domains with variable packing |

See [doc/install/APRON.md](doc/install/APRON.md) to build APRON. APRON
is not thread-safe: do not combine its domains with `-j N`.

## Usage

```bash
export PATH=/path/to/nikos-install/bin:$PATH

# Run the default analyses on a C file
ikos example.c

# Select the analyses and the abstract domain
ikos -a boa,nullity,dbz -d dbm example.c

# Enable the taint analysis with the POSIX profile
ikos -a taint --taint-profile posix example.c

# Render the results
ikos-report output.db
ikos-report -f sarif output.db > report.sarif
ikos-view output.db
```

To run the analyzer on bitcode you compiled yourself:

```bash
clang-20 -c -emit-llvm -g -O0 -Xclang -disable-O0-optnone -D__IKOS__ example.c -o example.bc
ikos-pp -opt=basic -entry-points=main example.bc -o example.pp.bc
ikos-analyzer -a=boa,dbz,nullity -d=interval -entry-points=main -proc=inter \
  --display-checks=all example.pp.bc -o output.db
```

`ikos-analyzer` requires `-a` and `-entry-points`. The complete reference of
the tools is in [doc/USAGE.md](doc/USAGE.md).

## Library integration

The libraries `libikos-ar.a` (Abstract Representation) and
`libikos-llvm-to-ar.a` (LLVM to AR translation) are installed under `lib/`, with
their headers under `include/`. A CMake project can use them with:

```cmake
set(NIKOS_PREFIX "/path/to/nikos-install")
target_include_directories(mytool PRIVATE ${NIKOS_PREFIX}/include)
target_link_libraries(mytool
  ${NIKOS_PREFIX}/lib/libikos-llvm-to-ar.a
  ${NIKOS_PREFIX}/lib/libikos-ar.a)
```

The analyzer itself is a program, not a library.

## Installation packages

Every tagged release publishes a Debian package for Ubuntu 24.04, built by the
continuous integration workflow with `packaging/deb/build.sh`. The package
installs NIKOS under `/opt/nikos`, links the tools into `/usr/bin`, and depends
on the `clang-20` and `llvm-20` packages of [apt.llvm.org](https://apt.llvm.org).
`script/install.sh` adds that repository and installs the latest release:

```bash
curl -sSfL https://raw.githubusercontent.com/alternative-intelligence-cp/nikos/main/script/install.sh | sudo bash
```

`packaging/rpm/nikos.spec` and `packaging/flatpak/` contain RPM and Flatpak
recipes, which are not built by the continuous integration. A Docker image can
be built from the `Dockerfile`; see [doc/DOCKER.md](doc/DOCKER.md).

## Tests

```bash
cd build
make check
```

`make check` builds the test programs and runs `ctest`; to run the tests in
parallel, build the `build-core-tests`, `build-frontend-llvm-tests` and
`build-analyzer-tests` targets, then run `ctest -j$(nproc)`.

The suite contains the unit tests of the abstract domains, the regression tests
of the `ikos-pp` passes, the regression tests of `ikos-import` (LLVM assembly
files whose expected AR is written as FileCheck directives), and the regression
tests of the analyses. The `ikos-import` tests are documented in
[doc/LLVM20_AR_CHANGES.md](doc/LLVM20_AR_CHANGES.md); after a change of the
importer, `script/regen_checks.py` rewrites their expectations from the actual
output, which must then be reviewed.

## Documentation

- [doc/USAGE.md](doc/USAGE.md): user guide of the tools, checkers and output database.
- [doc/OVERVIEW.md](doc/OVERVIEW.md): architecture of the code base.
- [doc/LLVM20_AR_CHANGES.md](doc/LLVM20_AR_CHANGES.md): how the LLVM 20 port affects the AR and the importer tests.
- [TROUBLESHOOTING.md](TROUBLESHOOTING.md): build and run-time issues.
- [CHANGELOG.md](CHANGELOG.md): release history.

## Contributing

Bug reports and pull requests are welcome; see
[CONTRIBUTING.md](CONTRIBUTING.md). NIKOS is developed by
[Alternative Intelligence](https://github.com/alternative-intelligence-cp) and
is used by the [Nitpick](https://github.com/alternative-intelligence-cp/nitpick)
verification toolchain.

## License

NIKOS is released under the NASA Open Source Agreement (NOSA) version 1.3,
inherited from IKOS. See [LICENSE.txt](LICENSE.txt).

IKOS was developed by the Software Verification and Validation team of the NASA
Ames Research Center.
