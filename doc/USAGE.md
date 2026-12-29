# NIKOS user guide

NIKOS analyzes C and C++ programs by abstract interpretation: it computes an
over-approximation of the values of the variables at every statement of the
program, and checks properties such as the absence of buffer overflows or null
pointer dereferences against it. Every check is reported as *safe* (proved),
*error* (proved to fail on every execution reaching the statement), *warning*
(may fail) or *unreachable* (dead code).

This guide describes the tools, their options, the checkers, the abstract
domains, the results database and the integration in a build or a continuous
integration pipeline. For the installation, see the
[README](../README.md).

## Contents

- [Tools](#tools)
- [Quick start](#quick-start)
- [The ikos driver](#the-ikos-driver)
- [Checkers](#checkers)
- [Taint analysis configuration](#taint-analysis-configuration)
- [Abstract domains](#abstract-domains)
- [Interprocedural and intraprocedural analysis](#interprocedural-and-intraprocedural-analysis)
- [Running the tools by hand](#running-the-tools-by-hand)
- [Intrinsics](#intrinsics)
- [Reports](#reports)
- [Results database](#results-database)
- [Analyzing a project with ikos-scan](#analyzing-a-project-with-ikos-scan)
- [Continuous integration](#continuous-integration)
- [Limitations](#limitations)

## Tools

| Tool | Purpose |
|---|---|
| `ikos` | Driver: compiles a C or C++ file, runs `ikos-pp` and `ikos-analyzer`, prints the report. |
| `ikos-scan` | Wraps a build system (`ikos-scan make`) to analyze every program it links. `ikos-scan-cc`, `ikos-scan-c++` and `ikos-scan-extract` are its helpers. |
| `ikos-analyzer` | The analyzer: translates LLVM bitcode to the Abstract Representation (AR), runs the value analysis and the checkers, writes the results database. |
| `ikos-pp` | Preprocessor: runs the LLVM passes required by the analyzer on bitcode. |
| `ikos-import` | Prints the AR of a bitcode file (debugging of the translation). |
| `ikos-report` | Renders a results database as text, JSON, SARIF, JUnit or CSV. |
| `ikos-view` | Web interface to browse a results database. |
| `ikos-config` | Prints the installation paths and the build configuration (`ikos-config --has-apron`). |
| `ikos-serve`, `nikos-bridge` | REST API over a results database and a summary of a SARIF report; installed in `<prefix>/libexec/bin/`. `ikos-serve` requires the optional `fastapi` and `uvicorn` packages (`<prefix>/libexec/bin/pip install fastapi uvicorn`). |

## Quick start

```bash
ikos example.c
```

The driver compiles `example.c` with the clang NIKOS was built with,
preprocesses the bitcode, runs the default analyses from the `main` function,
and prints a report:

```
[*] Compiling example.c
[*] Running ikos preprocessor
[*] Running ikos analyzer
[*] Translating LLVM bitcode to AR
[*] Running liveness analysis
[*] Running widening hint analysis
[*] Running interprocedural value analysis
[*] Analyzing entry point 'main'
[*] Checking properties for entry point 'main'

# Time stats:
clang        : 0.034 sec
ikos-analyzer: 0.013 sec
ikos-pp      : 0.005 sec

# Summary:
Total number of checks                : 2
Total number of unreachable checks    : 0
Total number of safe checks           : 1
Total number of definite unsafe checks: 1
Total number of warnings              : 0

The program is definitely UNSAFE

# Results
example.c: In function 'main':
example.c:3:10: error: buffer overflow, accessing index 2 of local variable 'a' of 2 elements
  return a[2];
         ^
```

The results are stored in `output.db` (see `-o`), which `ikos-report` and
`ikos-view` render again:

```bash
ikos-report output.db                  # text report
ikos-report -f sarif output.db         # SARIF, for code scanning tools
ikos-report --status-filter='*' output.db   # including the safe checks
ikos-view output.db                    # web interface on http://localhost:8080
```

Common variations:

```bash
ikos -a boa,nullity,dbz example.c      # select the checkers
ikos -a '*' example.c                  # every checker
ikos -a '*,-dbg' example.c             # every checker but one
ikos -d dbm example.c                  # relational abstract domain
ikos -e main,worker example.c          # several entry points
ikos --proc=intra example.c            # intraprocedural analysis
ikos -a taint --taint-profile posix example.c   # taint analysis
ikos -I include -DDEBUG=1 example.cpp  # preprocessor options for clang
```

## The ikos driver

`ikos [options] file` accepts a C file (`.c`), a C++ file (`.cpp`, `.cc`, ...),
LLVM bitcode (`.bc`) or LLVM assembly (`.ll`). C++ files are compiled with
`-std=c++17`. The main options are:

| Option | Default | Description |
|---|---|---|
| `-a`, `--analyses` | `boa,dbz,nullity,prover,uva,sio,shc,pcmp,sound,fca,dca,dfa,dbg` | Checkers to run, comma separated. `*` selects all of them, `-name` removes one. |
| `-d`, `--domain` | `interval` | Abstract domain of the value analysis (see [Abstract domains](#abstract-domains)). |
| `-e`, `--entry-points` | `main` | Entry points of the analysis, comma separated. |
| `--proc` | `inter` | `inter` (interprocedural) or `intra` (intraprocedural) analysis. |
| `-j`, `--jobs` | `1` | Number of threads of the interprocedural analysis. Do not use with the APRON domains. |
| `--globals-init` | `skip-big-arrays` | Initialization of the global variables: `all`, `skip-big-arrays`, `skip-strings` or `none`. |
| `--widening-delay` | `1` | Loop iterations before widening; `--widening-delay-functions=f:N` per function; `--widening-period`, `--widening-strategy=widen\|join`, `--narrowing-strategy=narrow\|meet`, `--narrowing-iterations` tune the fixpoint. |
| `--no-fixpoint-cache` | | Do not cache the fixpoints of the called functions (less memory, more time). |
| `--partitioning` | | Partition the abstract states: `return` (on the return values), `manual` (with `__ikos_partitioning_*`) or `no`. |
| `--hardware-addresses=x-y,...` | | Ranges of addresses that may be accessed directly (memory-mapped hardware). `--hardware-addresses-file=<file>` reads them from a file. |
| `--argc=N` | | Value of `argc` for `main`. |
| `--taint-profile=<name>`, `--taint-config=<file>` | | Configuration of the taint analysis (see [Taint analysis configuration](#taint-analysis-configuration)). |
| `-I`, `-D`, `-W`, `-w`, `-m` | | Passed to clang. |
| `--opt` | `basic` | Optimization level of `ikos-pp`: `none`, `basic` or `aggressive`. |
| `--inline-all` | | Inline every function in `ikos-pp` (`aggressive` level only). |
| `-o`, `--output-db` | `output.db` | Results database. `--rm-db` deletes it after the report. |
| `-f`, `--format` | `auto` | Report format: `auto` (text when there are fewer than 15 entries), `text`, `json`, `sarif`, `junit`, `csv`, `web` (starts `ikos-view`) or `no`. `--report-file=<file>` writes it to a file. |
| `--status-filter` | `error,warning,unreachable` | Statuses to report: `*`, `error`, `warning`, `safe`, `unreachable`. |
| `--report-verbosity` | `1` | From 1 to 4; 3 and more print the call stacks. |
| `--display-times`, `--display-summary` | `short`, `full` | `full`, `short` or `no`. |
| `--display-checks`, `--display-inv` | `no` | Print the checks or the invariants during the analysis: `all`, `fail` or `no`. |
| `--save-temps`, `--temp-dir` | | Keep the intermediate bitcode files. |
| `--cpu=<seconds>`, `--mem=<megabytes>` | | Resource limits of the analysis. |
| `--color`, `--log`, `--progress` | | Terminal colors, log level (`none` to `all`), progress report (`auto`, `interactive`, `linear`, `no`). |
| `--no-checks`, `--no-liveness`, `--no-pointer`, `--no-widening-hints`, `--no-type-check`, `--no-simplify-cfg`, `--no-libc`, `--no-libcpp`, `--no-libikos` | | Disable an analysis, a pass or the models of a library. |
| `--display-llvm`, `--display-ar`, `--trace-ar-stmts`, `--display-liveness`, `--display-pointer`, `--display-function-pointer`, `--display-fixpoint-parameters`, `--generate-dot`, `--generate-dot-dir` | | Debugging output of the analyzer. |

`ikos --help` lists every option.

## Checkers

| Option | Checker | Reports (check kinds) |
|---|---|---|
| `boa` | Buffer Overflow Analysis | out-of-bounds memory accesses (`buffer-overflow`), calls to `gets` (`buffer-overflow-gets`), accesses to freed or returned memory (`use-after-free`, `use-after-return`), accesses through invalid pointers |
| `dbz` | Division by Zero Analysis | integer divisions and remainders by zero (`division-by-zero`) |
| `nullity` | Null Pointer Dereference Analysis | dereferences of null pointers (`null-pointer-deref`) |
| `prover` | Assertion Prover | `__ikos_assert(condition)` that may not hold (`assert`) |
| `upa` | Unaligned Pointer Analysis | misaligned memory accesses (`unaligned-pointer`) |
| `uva` | Uninitialized Variable Analysis | reads of uninitialized variables (`uninitialized-variable`) |
| `sio` | Signed Integer Overflow Analysis | `signed-int-overflow`, `signed-int-underflow` |
| `uio` | Unsigned Integer Overflow Analysis | `unsigned-int-overflow`, `unsigned-int-underflow` |
| `shc` | Shift Count Analysis | shift amounts that are negative or not smaller than the bit width (`shift-count`) |
| `poa` | Pointer Overflow Analysis | pointer arithmetic overflows (`pointer-overflow`) |
| `pcmp` | Pointer Comparison Analysis | comparisons of pointers to different memory objects (`pointer-comparison`, `null-pointer-comparison`, `invalid-pointer-comparison`) |
| `sound` | Soundness Analysis | statements the analysis cannot model soundly: writes through unknown pointers (`ignored-store`, `ignored-memory-copy`, `ignored-memory-move`, `ignored-memory-set`, `ignored-free`), side effects of unknown functions (`ignored-call-side-effect`, `ignored-call-side-effect-pointer-param`) and recursive calls (`recursive-function-call`) |
| `fca` | Function Call Analysis | calls through function pointers that do not designate a function or whose signature does not match (`function-call`, `unknown-function-call-pointer`, `function-call-inline-asm`) |
| `dca` | Dead Code Analysis | unreachable statements (`unreachable`) |
| `dfa` | Double Free Analysis | double and invalid frees (`free`) |
| `dbg` | Debugger | prints the output of `__ikos_print_values()` and `__ikos_print_invariant()` |
| `watch` | Memory Watcher | prints the writes to the memory registered with `__ikos_watch_mem()` |
| `concurrency` | Concurrency Analysis | accesses to shared memory (globals, heap) while no mutex is held and other threads may run (`data-race`, warnings), mutexes acquired twice (`deadlock`) |
| `taint` | Taint Analysis | untrusted data reaching a sensitive function: `command-injection`, `path-traversal`, `format-string`, `sql-injection` |
| `uaf` | Use-After-Free Analysis | accesses to freed memory (`use-after-free`) and to the frame of a returned function (`use-after-return`), as a dedicated checker with its own precision |
| `uam` | Use-After-Move Analysis | dereferences of a pointer read from a moved-from C++ object, such as a `std::unique_ptr` (`use-after-move`) |

The `ikos` driver runs `boa dbz nullity prover uva sio shc pcmp sound fca dca
dfa dbg` by default. `ikos-analyzer` has no default: `-a` is mandatory.

Notes on the checkers added by NIKOS:

- `taint` requires a configuration of sources, sinks and sanitizers; the
  driver passes the default one (see the next section).
- `concurrency` is an intraprocedural lockset analysis. It recognizes
  `pthread_mutex_lock`, `pthread_mutex_unlock`, `pthread_create`,
  `pthread_join`, `std::mutex`, `std::lock_guard`, `std::unique_lock` and
  `std::thread`. Functions other than `main` are analyzed as if other threads
  may be running, so their unprotected accesses to shared memory are reported
  as warnings; a program that never creates a thread is not reported in `main`.
  A guard object is identified by itself, not by the mutex it locks.
- `uaf` leaves the null, unknown and uninitialized pointers to `nullity`,
  `boa` and `uva`; `boa` also reports use after free.
- `uam` records the objects passed to a move constructor or a move assignment
  operator; a moved-from object is marked as a whole, and reading a pointer
  from it and dereferencing it is reported as an error when the pointer is
  null, and as a warning when it may be null. Reassigning the object clears
  the mark. If the standard library asserts on the dereference (libstdc++
  assertions, enabled by default in unoptimized builds), the accessor aborts
  before the dereference, which is then unreachable and reported as a
  warning only.

## Taint analysis configuration

The taint analysis tracks the data returned by the *sources* or written into
the memory they receive, propagates it through assignments, arithmetic, the
string and memory functions of the C library, and unknown functions, and
reports the calls to *sinks* whose sensitive arguments are tainted. *Sanitizers*
return untainted data.

The configuration is a JSON file:

```json
{
  "sources": ["getenv", "fgets", "recv", "read", "scanf"],
  "sinks": [
    {"name": "system", "type": "CommandInjection", "sensitive_args": [0]},
    {"name": "fopen",  "type": "PathTraversal",    "sensitive_args": [0]},
    {"name": "printf", "type": "FormatString",     "sensitive_args": [0]},
    {"name": "sqlite3_exec", "type": "SQLInjection", "sensitive_args": [1]}
  ],
  "sanitizers": ["realpath"]
}
```

The sink types are `CommandInjection`, `PathTraversal`, `FormatString` and
`SQLInjection`; `sensitive_args` lists the zero-based indexes of the arguments
to check. A sink receiving definitely tainted data is an error, possibly
tainted data a warning.

`<prefix>/share/ikos/taint_config.json` is the default configuration and
`<prefix>/share/ikos/profiles/` contains the `posix`, `web` and `sql`
profiles. With the driver:

```bash
ikos -a taint example.c                        # default configuration
ikos -a taint --taint-profile web example.c    # a profile
ikos -a taint --taint-config my.json example.c # a file
```

`ikos-analyzer -a=taint` requires `-taint-config=<file>`.

## Abstract domains

The abstract domain of the value analysis is selected with `-d`. The interval
domain is the default and the fastest; the relational domains relate the
variables to each other (for instance `i < n`) and prove more properties at a
higher cost.

| Option | Domain | |
|---|---|---|
| `interval` | intervals | default |
| `congruence` | congruences | |
| `interval-congruence` | reduced product of intervals and congruences | |
| `dbm` | difference-bound matrices (zones) | relational |
| `var-pack-dbm` | difference-bound matrices with variable packing | relational, scales better |
| `var-pack-dbm-congruence` | reduced product of the previous domain and congruences | relational |
| `gauge` | gauges | loop counters |
| `gauge-interval-congruence` | reduced product of gauges, intervals and congruences | |
| `apron-interval`, `apron-octagon`, `apron-polka-polyhedra`, `apron-polka-linear-equalities`, `apron-ppl-polyhedra`, `apron-ppl-linear-congruences`, `apron-pkgrid-polyhedra-lin-cong` | APRON domains | require a build with APRON |
| `var-pack-apron-octagon`, `var-pack-apron-polka-polyhedra`, `var-pack-apron-polka-linear-equalities`, `var-pack-apron-ppl-polyhedra`, `var-pack-apron-ppl-linear-congruences`, `var-pack-apron-pkgrid-polyhedra-lin-cong` | APRON domains with variable packing | require a build with APRON |

Without APRON, `dbm` and `var-pack-dbm` are the relational options. The APRON
domains are available when NIKOS was built with `-DAPRON_ROOT`
(`ikos-config --has-apron` tells); using them otherwise fails with
`ikos was compiled without apron support`. APRON is not thread-safe: do not
combine its domains with `-j`.

## Interprocedural and intraprocedural analysis

With `--proc=inter` (the default), the analysis starts from the entry points
and analyzes the called functions in the context of each call, as if they were
inlined, caching their fixpoints. Recursive calls are not followed: they are
treated as calls to unknown functions and reported by the `sound` checker.

With `--proc=intra`, every function with a body is analyzed separately with
unknown parameters, and every call to a function of the program is treated as
a call to an unknown function (its result and the memory it may reach are
unknown afterwards). The intraprocedural analysis is faster and finds the bugs
that do not depend on the calling context, at the price of more warnings;
`--entry-points` is still required.

Calls to functions without a body (library functions, unless they have a
built-in model) return unknown values and may modify the memory reachable
from their pointer arguments.

## Running the tools by hand

The driver runs the following pipeline, which can be run manually to analyze
bitcode produced by another build:

```bash
clang-20 -c -emit-llvm -g -O0 -Xclang -disable-O0-optnone -D__IKOS__ \
  -D_FORTIFY_SOURCE=0 example.c -o example.bc
ikos-pp -opt=basic -entry-points=main example.bc -o example.pp.bc
ikos-analyzer -a=boa,dbz,nullity -d=interval -entry-points=main -proc=inter \
  example.pp.bc -o output.db
ikos-report output.db
```

- `-g` is required: the translation to AR uses the debug information to
  recover the types (signedness, pointer element types). `-O0` keeps the
  program close to the source, and `-Xclang -disable-O0-optnone` lets
  `ikos-pp` optimize it. `-D__IKOS__` enables the [intrinsics](#intrinsics).
- `ikos-pp` levels: `none` runs only the passes required by the translation
  (lowering of switches, atomics, constant expressions, selects, sized and
  aligned C++ allocation functions, modeling of `std::thread`); `basic` adds
  the promotion of memory to registers and the removal of dead code;
  `aggressive` runs the LLVM optimization passes and is not recommended, as
  they can make the program harder to analyze; `custom` runs the passes given
  by flags (see `ikos-pp --help`). `--inline-all` inlines the functions at the
  `aggressive` level.
- `ikos-analyzer` requires `-a` and `-entry-points`. Its options mirror the
  driver's (`ikos-analyzer --help`); `--display-checks=all` prints every check
  during the analysis and `--display-inv=fail` the invariants of the failed
  checks. The analyzer exits with 0 when the analysis completes, whatever the
  results, and with a non-zero code when it fails (unreadable bitcode,
  translation error, unknown entry point, missing taint configuration, ...).
- `ikos-import -format=text example.pp.bc` prints the AR.

## Intrinsics

`#include <ikos/analyzer/intrinsic.h>` (installed under `<prefix>/include`)
declares functions interpreted by the analyzer when the program is compiled
with `-D__IKOS__`; they are no-ops otherwise.

| Function | Effect |
|---|---|
| `__ikos_assert(int condition)` | Checked by the `prover` checker. |
| `__ikos_nondet_int()`, `__ikos_nondet_uint()` | Return an unknown value. |
| `__ikos_check_mem_access(const void* ptr, size_t size)`, `__ikos_check_string_access(const char* str)` | Check that the memory is accessible (`boa`). |
| `__ikos_assume_mem_size(const void* ptr, size_t size)` | Assume the size of the memory block. |
| `__ikos_forget_mem(void* ptr, size_t size)`, `__ikos_abstract_mem(void* ptr, size_t size)` | Forget or abstract the content of the memory. |
| `__ikos_watch_mem(const void* ptr, size_t size)` | Report the writes to the memory (`watch`). |
| `__ikos_print_values(const char* desc, ...)`, `__ikos_print_invariant()` | Print the abstract values of the arguments, or the whole invariant (`dbg`). |
| `__ikos_partitioning_var_int(int)`, `__ikos_partitioning_join()`, `__ikos_partitioning_disable()` | Control the manual partitioning (`--partitioning=manual`). |

## Reports

`ikos-report [options] output.db` renders a results database:

| Option | Description |
|---|---|
| `-f`, `--format` | `text` (default), `json`, `sarif`, `junit`, `csv`, `web` (starts `ikos-view`), `auto`, `no` |
| `-o`, `--report-file` | Write the report to a file |
| `--status-filter` | `error,warning,unreachable` by default; `*` for every check, `safe` for the proved ones |
| `--analyses-filter` | Only the checks of the given checkers, e.g. `boa,nullity` |
| `-v`, `--report-verbosity` | 1 to 4; 3 and more print the call contexts |
| `-t`, `--times`, `-s`, `--summary` | `full`, `short` or `no` |
| `--display-raw-checks` | Print the raw checks of the database |
| `--web-port` | Port of `ikos-view` with `-f web` |

The text report prints the statements in the source, one line per check, with
a status (`error`, `warning`, `unreachable` or `safe`) and a message. The
JSON, SARIF (rule ids are the check kinds) and JUnit formats are meant for
tools; CSV for spreadsheets.

`ikos-view output.db [--port N] [--api-only]` serves the report on
`http://localhost:8080` with the checks displayed in the sources; `--api-only`
does not open a browser.

## Results database

The results are stored in an SQLite database with the following tables:

| Table | Columns |
|---|---|
| `checks` | `id`, `kind` (check kind), `checker`, `status`, `statement_id`, `operands` (JSON), `call_context_id`, `info` (JSON) |
| `statements` | `id`, `kind`, `function_id`, `file_id`, `line`, `column` |
| `functions` | `id`, `name`, `demangled`, `definition`, `file_id`, `line` |
| `files` | `id`, `path` (absolute path as compiled) |
| `operands` | `id`, `kind`, `repr` |
| `call_contexts` | `id`, `call_id`, `function_id`, `parent_id` |
| `memory_locations` | `id`, `kind`, `info` |
| `settings` | `name`, `value` (the options of the analysis) |
| `times` | `pass`, `time` |

`status` is 0 for safe, 1 for warning, 2 for error and 3 for unreachable.
`checker` is the index of the checker in the order `boa, dbz, nullity, prover,
upa, uva, sio, uio, shc, poa, pcmp, sound, fca, dca, dfa, dbg, watch,
concurrency, taint, uaf, uam` (from 0), and `kind` the index of the check kind
(see `analyzer/python/ikos/enums.py`). A statement can have several checks
(one per checker and call context). The messages of the text report are
generated by `ikos-report` from `kind`, `operands` and `info`.

```sql
-- Number of checks per status
SELECT status, COUNT(*) FROM checks GROUP BY status;

-- Errors with their location
SELECT f.path, s.line, s.column, c.kind
FROM checks c
JOIN statements s ON c.statement_id = s.id
JOIN files f ON s.file_id = f.id
WHERE c.status = 2
ORDER BY f.path, s.line;

-- Warnings and errors of the buffer overflow checker, per function
SELECT fn.name, COUNT(*)
FROM checks c
JOIN statements s ON c.statement_id = s.id
JOIN functions fn ON s.function_id = fn.id
WHERE c.checker = 0 AND c.status IN (1, 2)
GROUP BY fn.id ORDER BY COUNT(*) DESC;
```

## Analyzing a project with ikos-scan

`ikos-scan` runs a build command with the C and C++ compilers replaced by
wrappers that also produce LLVM bitcode, then offers to analyze every
executable the build links, with the default analyses of the `ikos` driver:

```bash
ikos-scan make
ikos-scan --taint make                        # plus the taint analysis (posix profile)
ikos-scan --taint --taint-config my.json make
```

The results of `program` are written to `program.db`. To run other analyses
or options on a binary of such a build, extract its bitcode and run the
driver on it:

```bash
ikos-scan-extract program -o program.bc
ikos -a boa,nullity,uaf -d dbm program.bc
```

## Continuous integration

The tools exit with 0 whenever the analysis completes, whatever the results,
so a gate on the findings reads them from the report or the database:

```bash
ikos -a boa,nullity,dbz -f junit --report-file report.xml src/main.c
ikos-report -f sarif -o report.sarif output.db
test "$(sqlite3 output.db 'SELECT COUNT(*) FROM checks WHERE status = 2')" -eq 0
```

The JUnit report can be published by the continuous integration service, and
the SARIF report uploaded to a code scanning service. The Debian package and
the Docker image (see [DOCKER.md](DOCKER.md)) install NIKOS in a job; a
GitHub Actions job for Ubuntu 24.04 looks like:

```yaml
jobs:
  analyze:
    runs-on: ubuntu-24.04
    steps:
      - uses: actions/checkout@v4
      - name: Install NIKOS
        run: curl -sSfL https://raw.githubusercontent.com/alternative-intelligence-cp/nikos/main/script/install.sh | sudo bash
      - name: Analyze
        run: |
          ikos -a boa,nullity,dbz,uva -f junit --report-file report.xml src/main.c
          test "$(sqlite3 output.db 'SELECT COUNT(*) FROM checks WHERE status = 2')" -eq 0
```

## Limitations

- Functions without a body and without a built-in model (see
  `ar/src/semantic/intrinsic.cpp` for the modeled ones) return unknown values,
  and the memory reachable from their pointer arguments becomes unknown; the
  `sound` checker reports the side effects the analysis ignores. Link the
  bitcode of the libraries (with `ikos-scan` or `llvm-link-20`) to analyze
  them with the program.
- Recursive functions are not analyzed through their recursive calls.
- The value analysis assumes a sequential execution; the `concurrency`
  checker is a separate lockset analysis.
- Inline assembly is not interpreted.
- Programs must be compiled with debug information (`-g`); without it, the
  pointer element types are unknown and the analysis loses precision.
