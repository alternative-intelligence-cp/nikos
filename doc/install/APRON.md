# Building NIKOS with APRON

[APRON](https://github.com/antoinemine/apron) is a library of numerical
abstract domains. NIKOS uses it for the relational domains listed in the
[README](../../README.md#apron-support): intervals, octagons, convex polyhedra
(Polka and PPL), linear equalities and linear congruences, and their variable
packing variants, selected with `-d apron-octagon`, `-d apron-polka-polyhedra`,
and so on.

APRON is optional. Without it, `dbm` and `var-pack-dbm` are the relational
domains of NIKOS. The Debian package and the Docker image are built without
APRON.

## 1. Prerequisites

NIKOS needs APRON with its PPL domains: the build of APRON requires GMP, MPFR
and the Parma Polyhedra Library (PPL). On Ubuntu:

```bash
sudo apt-get install -y build-essential perl libgmp-dev libmpfr-dev libppl-dev
```

The APRON packages of the distributions are not suitable: they are compiled
without PPL and NIKOS needs the `ap_ppl` and `ap_pkgrid` libraries. Build APRON
from source with GCC.

## 2. Build APRON

```bash
git clone --branch v0.9.15 https://github.com/antoinemine/apron.git
cd apron
./configure --prefix=$HOME/apron --no-ocaml --no-java
make -j$(nproc)
make install
```

`--prefix` is the installation directory, given to NIKOS afterwards.
`--no-ocaml` and `--no-java` disable the OCaml and Java bindings, which NIKOS
does not use and which require additional tools; `./configure --help` lists
the other options (`--ppl-prefix` when PPL is not installed in `/usr`).

The installation must contain:

```
$HOME/apron/include/ap_global0.h   (and ap_abstract0.h, box.h, oct.h, pk.h, pkeq.h, ap_ppl.h, ap_pkgrid.h)
$HOME/apron/lib/libapron.a
$HOME/apron/lib/libboxMPQ.a
$HOME/apron/lib/liboctMPQ.a
$HOME/apron/lib/libpolkaMPQ.a
$HOME/apron/lib/libap_ppl.a
$HOME/apron/lib/libap_pkgrid.a
$HOME/apron/lib/libitvMPQ.a
```

These are the headers and static libraries that `cmake/FindAPRON.cmake` looks
for; `libitvMPQ.a` is needed by the PPL and pkgrid domains. If `make install`
stops on the OCaml or Java parts, reconfigure with the options above.

## 3. Build NIKOS with APRON

Configure NIKOS with `APRON_ROOT` (the `APRON_INSTALL` environment variable is
also honored), then build and install as usual:

```bash
cd nikos/build
cmake -DAPRON_ROOT=$HOME/apron \
      -DLLVM_CONFIG_EXECUTABLE=/usr/lib/llvm-20/bin/llvm-config ..
make -j$(nproc)
make install
```

CMake prints `Found APRON: <path>` when the installation is complete. When it
is not, it prints `Could NOT find APRON. Please provide
-DAPRON_ROOT=/path/to/apron` and the build continues without APRON: check the
files listed above, and that GMP, MPFR and PPL are found.

After the installation, `ikos-config --has-apron` prints `true`.

## 4. Use the APRON domains

```bash
ikos -d apron-octagon example.c
ikos -d apron-polka-polyhedra example.c
ikos-analyzer -a=boa -d=var-pack-apron-octagon -entry-points=main example.pp.bc -o output.db
```

The available domains are:

| Option | Domain |
|---|---|
| `apron-interval` | intervals |
| `apron-octagon` | octagons |
| `apron-polka-polyhedra` | convex polyhedra (Polka) |
| `apron-polka-linear-equalities` | linear equalities (Polka) |
| `apron-ppl-polyhedra` | convex polyhedra (PPL) |
| `apron-ppl-linear-congruences` | linear congruences (PPL) |
| `apron-pkgrid-polyhedra-lin-cong` | reduced product of polyhedra and linear congruences |
| `var-pack-apron-octagon`, `var-pack-apron-polka-polyhedra`, `var-pack-apron-polka-linear-equalities`, `var-pack-apron-ppl-polyhedra`, `var-pack-apron-ppl-linear-congruences`, `var-pack-apron-pkgrid-polyhedra-lin-cong` | the same domains with variable packing, which partitions the variables into independent packs and scales better |

The relational domains are more precise than intervals (they relate the
variables to each other, e.g. `i < n`) and slower; polyhedra are the most
precise and the slowest, octagons a common middle ground.

APRON is not thread-safe: do not combine its domains with the parallel
analysis (`-j N`).

## 5. Troubleshooting

- `ikos was compiled without apron support`: NIKOS was configured without
  `APRON_ROOT`, or APRON was not found (see section 3). Reconfigure and rebuild.
- `undefined reference to ap_...` or `itv_...` when linking: the APRON
  installation is incomplete; check the libraries listed in section 2.
- `Could NOT find PPL` or `Could NOT find MPFR`: install `libppl-dev` and
  `libmpfr-dev`; when they are installed elsewhere than in the standard
  directories, give their location with `-DPPL_ROOT=/path/to/ppl` and `-DMPFR_ROOT=/path/to/mpfr`.
- `memory access violation` at run time with an APRON domain: a mismatch
  between the APRON headers and libraries, typically from a distribution
  package; build APRON from source as above.
