# Installing NIKOS on Ubuntu 24.04

This guide builds and installs NIKOS from source on Ubuntu 24.04 LTS
(Noble Numbat). The Debian package of the releases targets this Ubuntu version; see the
[README](../../README.md#installation-packages) to install it instead.

## 1. LLVM 20

Ubuntu 24.04 ships LLVM 18 by default. LLVM 20 is available from the
[apt.llvm.org](https://apt.llvm.org) repository:

```bash
sudo apt-get update
sudo apt-get install -y wget gnupg ca-certificates
wget -qO- https://apt.llvm.org/llvm-snapshot.gpg.key | sudo gpg --dearmor -o /usr/share/keyrings/llvm-archive-keyring.gpg
echo "deb [signed-by=/usr/share/keyrings/llvm-archive-keyring.gpg] http://apt.llvm.org/noble/ llvm-toolchain-noble-20 main" | sudo tee /etc/apt/sources.list.d/llvm-20.list
sudo apt-get update
sudo apt-get install -y llvm-20 llvm-20-dev llvm-20-tools clang-20
```

`llvm-20-dev` provides the headers and the CMake files of LLVM, `llvm-20-tools`
the `FileCheck` program used by the tests. Check the installation:

```bash
/usr/lib/llvm-20/bin/llvm-config --version   # 20.x.y
clang-20 --version
```

## 2. Other dependencies

```bash
sudo apt-get install -y cmake g++ libboost-dev libboost-filesystem-dev \
  libboost-thread-dev libboost-test-dev libgmp-dev libsqlite3-dev libtbb-dev \
  libedit-dev zlib1g-dev libzstd-dev nlohmann-json3-dev python3 python3-venv \
  python3-pip
```

| Package | Purpose |
|---|---|
| `cmake`, `g++` | build system (CMake 3.14 or later) and C++17 compiler (Ubuntu 24.04 ships GCC 13) |
| `libboost-dev`, `libboost-filesystem-dev`, `libboost-thread-dev`, `libboost-test-dev` | Boost 1.55 or later (Ubuntu 24.04 ships Boost 1.83); the test framework is used by the unit tests of `core` |
| `libgmp-dev` | GMP, arbitrary precision arithmetic |
| `libsqlite3-dev` | SQLite, the output database |
| `libtbb-dev` | oneTBB, the parallel analysis |
| `libedit-dev`, `zlib1g-dev`, `libzstd-dev` | libraries required by the LLVM libraries NIKOS links against |
| `nlohmann-json3-dev` | JSON parser of the taint configuration; CMake downloads it when it is missing |
| `python3`, `python3-venv`, `python3-pip` | the `ikos` drivers are Python programs installed in a virtual environment |

## 3. Build

```bash
git clone https://github.com/alternative-intelligence-cp/nikos.git
cd nikos
mkdir build && cd build
cmake -DCMAKE_INSTALL_PREFIX=/path/to/nikos-install \
      -DLLVM_CONFIG_EXECUTABLE=/usr/lib/llvm-20/bin/llvm-config ..
make -j$(nproc)
```

The main CMake options are:

| Option | Default | Description |
|---|---|---|
| `CMAKE_INSTALL_PREFIX` | `<nikos>/install` | installation directory |
| `CMAKE_BUILD_TYPE` | `Release` | `Debug` builds with assertions and without optimizations |
| `LLVM_CONFIG_EXECUTABLE` | `llvm-config-20` found in the `PATH` | `llvm-config` of the LLVM installation to use |
| `CLANG_EXECUTABLE` | the `clang` of that LLVM installation | clang used by the `ikos` driver to compile the analyzed programs |
| `APRON_ROOT` | none | APRON installation, see [APRON.md](APRON.md) |
| `INSTALL_PYTHON_VIRTUALENV` | `ON` | create the python virtual environment at install time; with `OFF`, `PYTHON_VENV_EXECUTABLE` must be the python of an existing virtual environment in which the `ikos` package is then installed by hand |

CMake stops with `LLVM 20 is required.` when `llvm-config` belongs to another
version of LLVM, and with `LLVM and Clang versions do not match.` when the
clang it found is not the one of LLVM 20; pass `LLVM_CONFIG_EXECUTABLE` and
`CLANG_EXECUTABLE` explicitly in that case.

## 4. Install

```bash
make install
```

`make install` copies the tools into `<prefix>/bin`, the libraries and headers
into `<prefix>/lib` and `<prefix>/include`, the taint configuration into
`<prefix>/share/ikos`, and creates a python virtual environment in
`<prefix>/libexec` in which it installs the `ikos` package with `pip`. This
last step downloads `pip`, `setuptools`, `wheel` and `pygments` and therefore
needs network access.

Add the tools to the `PATH`:

```bash
export PATH=/path/to/nikos-install/bin:$PATH
ikos --version
```

## 5. Tests

```bash
cd build
make check
```

`make check` builds the test programs and runs `ctest`; every test should pass.

## 6. First analysis

Write the following program in `overflow.c`:

```c
int main(void) {
  int a[2] = {0, 0};
  return a[2];
}
```

and run the buffer overflow analysis:

```bash
ikos -a boa overflow.c
```

The output ends with:

```
# Summary:
Total number of checks                : 2
Total number of unreachable checks    : 0
Total number of safe checks           : 1
Total number of definite unsafe checks: 1
Total number of warnings              : 0

The program is definitely UNSAFE

# Results
overflow.c: In function 'main':
overflow.c:3:10: error: buffer overflow, accessing index 2 of local variable 'a' of 2 elements
  return a[2];
         ^
```

The results are also stored in `output.db`, which `ikos-report` renders in
several formats (for instance `ikos-report -f sarif output.db`) and
`ikos-view` in a web browser. See [USAGE.md](../USAGE.md) for the options of
the tools.

## 7. Troubleshooting

See [TROUBLESHOOTING.md](../../TROUBLESHOOTING.md). The most common problems
on Ubuntu 24.04 are an LLVM of another version picked up by CMake (pass
`-DLLVM_CONFIG_EXECUTABLE=/usr/lib/llvm-20/bin/llvm-config`), a missing
`python3-venv` package (`make install` fails while creating the virtual
environment), and a missing `libzstd-dev` package (CMake reports that the
target `zstd::libzstd_shared` of `LLVMSupport` was not found).

## See also

- [APRON.md](APRON.md): building APRON to enable the relational abstract domains.
- The [README](../../README.md#installation-packages) for the Debian package and the Docker image.
