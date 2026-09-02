# Troubleshooting

Common problems when building and running NIKOS. For anything else, please
open a [GitHub issue](https://github.com/alternative-intelligence-cp/nikos/issues).

## Building

### `Could NOT find LLVM` or `LLVM 20 is required.`

NIKOS requires LLVM 20, which Ubuntu 22.04 and 24.04 do not ship. Add the
[apt.llvm.org](https://apt.llvm.org) repository as described in the
[README](README.md#building-from-source), install `llvm-20-dev`, and give the
path of `llvm-config` to CMake, otherwise CMake may pick the LLVM 17 or 18 of
the distribution:

```bash
cmake -DLLVM_CONFIG_EXECUTABLE=/usr/lib/llvm-20/bin/llvm-config ..
```

### `Could NOT find Clang` or `LLVM and Clang versions do not match.`

Install `clang-20`. If several versions of clang are installed, pass the path
explicitly:

```bash
cmake -DCLANG_EXECUTABLE=/usr/lib/llvm-20/bin/clang ..
```

### The configuration downloads nlohmann/json

The analyzer uses the header-only [nlohmann/json](https://github.com/nlohmann/json)
library. When it is not installed, CMake downloads it, which requires network
access. Install `nlohmann-json3-dev` (Debian, Ubuntu) or `nlohmann-json`
(Homebrew) to avoid the download.

### `make install` fails while creating the python virtual environment

`make install` creates a python virtual environment in `<prefix>/libexec` and
installs the `ikos` python package in it with `pip`. This requires the python
`venv` module (`python3-venv` on Debian and Ubuntu) and network access to
download `pip`, `setuptools`, `wheel` and `pygments`. To use an existing
virtual environment instead, configure with:

```bash
cmake -DINSTALL_PYTHON_VIRTUALENV=OFF \
      -DPYTHON_VENV_EXECUTABLE=/path/to/venv/bin/python ..
```

and install the package yourself after `make install`:

```bash
/path/to/venv/bin/python -m pip install build/analyzer/python
```

### `cannot find -lLLVMCore` or `Two passes with the same argument (-domtree) attempted to be registered!`

LLVM is available as a single shared library (`libLLVM.so`) only, or shared and
static LLVM libraries are mixed. Link against the shared library:

```bash
cmake -DIKOS_LINK_LLVM_DYLIB=ON ..
```

## Running

### `ikos: command not found`

Add `<prefix>/bin` to the `PATH`. The Debian package links the tools into
`/usr/bin`.

### `AssertionError: could not find clang executable`

The `ikos` driver runs the clang found when NIKOS was configured, and
`ikos-scan` runs the `llvm-link` of the same LLVM installation. Install
`clang-20` and `llvm-20`, or rebuild NIKOS against the installed toolchain.

### The taint analysis reports a missing configuration

`ikos-analyzer -a=taint` requires `-taint-config=<file>`. The `ikos` driver
passes `share/ikos/taint_config.json` by default, a profile of
`share/ikos/profiles/` with `--taint-profile`, or a file with `--taint-config`.

### Exited with signal SIGKILL (out of memory)

The analysis ran out of memory. In order of preference:

1. Disable the fixpoint cache, which trades memory for time:
   `ikos --no-fixpoint-cache example.c`
2. Use the intraprocedural analysis: `ikos --proc=intra example.c`
3. Analyze the translation units separately, or restrict the entry points with
   `--entry-points`.

### Unknown library functions produce warnings

The return values and side effects of functions without a body or a built-in
model are unknown to the analysis, which reports warnings at the calls that
depend on them. Link the bitcode of the library with `ikos-scan` when its
sources are available, or restrict the analysis with `--entry-points`.

### `__memcpy_chk` and other fortified functions

With `-D_FORTIFY_SOURCE`, glibc replaces `memcpy`, `memset` and other
functions by checked variants that the analyzer does not model. The `ikos`
driver compiles with `-D_FORTIFY_SOURCE=0`; do the same when compiling bitcode
yourself:

```bash
clang-20 -D_FORTIFY_SOURCE=0 -c -emit-llvm -g -O0 -Xclang -disable-O0-optnone -D__IKOS__ example.c -o example.bc
```

### Multi-threaded programs

The value analysis assumes a sequential execution: the invariants it computes
do not account for interleavings, so the results on shared data modified by
several threads are unsound. The `concurrency` checker is a separate lockset
analysis that reports accesses to shared memory without a held mutex and
mutexes acquired twice in `pthread` and `std::thread` programs.

## APRON

### `memory access violation` when using an APRON domain

The APRON packages of some distributions are broken. Build APRON from source as
described in [doc/install/APRON.md](doc/install/APRON.md) and configure NIKOS
with `-DAPRON_ROOT=/path/to/apron`.

### `undefined reference to ap_...` when linking with APRON

The APRON libraries must be linked in a specific order, and `libitvMPQ` is
needed by the PPL and pkgrid domains; `cmake/FindAPRON.cmake` handles both when
`-DAPRON_ROOT` points to a complete installation with `include/` and `lib/`.

### Crashes with an APRON domain and `-j`

APRON is not thread-safe. Do not combine the APRON domains with the parallel
analysis (`-j N`).
