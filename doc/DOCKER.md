# Docker

The `Dockerfile` at the root of the repository builds an image containing
NIKOS and the clang-20 toolchain, so that C and C++ programs can be analyzed
without installing LLVM 20 locally. The image is built from the sources of the
checkout.

## Building the image

```bash
docker build -t nikos .
```

The first stage builds NIKOS on Ubuntu 24.04. The second stage copies the
install tree (`/opt/nikos`) into a runtime image with `clang-20`, `llvm-20` and
the runtime libraries.

## Analyzing a program

The entry point of the image is the `ikos` driver. Mount the directory that
contains the sources on `/work`, the working directory of the container:

```bash
docker run --rm -v "$(pwd)":/work nikos example.c
docker run --rm -v "$(pwd)":/work nikos -a boa,nullity,dbz -d dbm example.c
```

The results are written to `output.db` in the mounted directory. The other
tools are run with `--entrypoint`:

```bash
docker run --rm -v "$(pwd)":/work --entrypoint ikos-report nikos output.db
docker run --rm -v "$(pwd)":/work --entrypoint ikos-report nikos -f sarif output.db
```

## Analyzing bitcode

Bitcode compiled outside of the container is preprocessed and analyzed with
`ikos-pp` and `ikos-analyzer`:

```bash
clang-20 -c -emit-llvm -g -O0 -Xclang -disable-O0-optnone -D__IKOS__ example.c -o example.bc
docker run --rm -v "$(pwd)":/work --entrypoint ikos-pp nikos \
    -opt=basic -entry-points=main example.bc -o example.pp.bc
docker run --rm -v "$(pwd)":/work --entrypoint ikos-analyzer nikos \
    -a=boa,dbz,nullity -d=interval -entry-points=main -proc=inter \
    example.pp.bc -o output.db
```

## Docker Compose

`docker/docker-compose.yml` defines the `nikos` service (the `ikos` driver) and
the `nikos-analyzer` service (`ikos-analyzer`). Both mount the current
directory on `/work`:

```bash
docker compose -f docker/docker-compose.yml build
docker compose -f docker/docker-compose.yml run --rm nikos example.c
docker compose -f docker/docker-compose.yml run --rm nikos-analyzer \
    -a=boa -d=interval -entry-points=main example.pp.bc -o output.db
```

## Image details

| Property | Value |
|---|---|
| Base image | `ubuntu:24.04` |
| Install prefix | `/opt/nikos`, on the `PATH` |
| Entry point | `ikos` |
| Toolchain | `clang-20` and `llvm-20` from [apt.llvm.org](https://apt.llvm.org) |
| APRON | not included; build from source with `-DAPRON_ROOT` to use the APRON domains |
