# RPM package

`nikos.spec` builds an RPM package of NIKOS for Fedora and RHEL-compatible
distributions. The package installs NIKOS under `/opt/nikos` and links the tools
into `/usr/bin`. It is not built by the continuous integration; the Debian
package is the packaged distribution that is tested on every release.

## Prerequisites

A Fedora release whose default LLVM is version 20 (Fedora 42 or later), with:

```bash
sudo dnf install -y rpm-build rpmdevtools cmake gcc-c++ llvm-devel clang-devel \
    boost-devel json-devel gmp-devel sqlite-devel tbb-devel libedit-devel \
    zlib-devel python3
```

`make install` creates a python virtual environment, which downloads `pip`,
`setuptools`, `wheel` and `pygments`: the build requires network access.

## Building

```bash
rpmdev-setuptree
cp nikos.spec ~/rpmbuild/SPECS/
spectool -g -R ~/rpmbuild/SPECS/nikos.spec
rpmbuild -ba ~/rpmbuild/SPECS/nikos.spec
```

The package is written to `~/rpmbuild/RPMS/x86_64/`.

## Installing

```bash
sudo dnf install -y ~/rpmbuild/RPMS/x86_64/nikos-*.x86_64.rpm
ikos --version
```

## Building from another distribution

The spec file can be built in a Fedora container:

```bash
docker run --rm -v "$(pwd)":/src:ro fedora:42 bash -c "
  dnf install -y rpm-build rpmdevtools cmake gcc-c++ llvm-devel clang-devel \
    boost-devel json-devel gmp-devel sqlite-devel tbb-devel libedit-devel \
    zlib-devel python3 &&
  rpmdev-setuptree &&
  cp /src/nikos.spec ~/rpmbuild/SPECS/ &&
  spectool -g -R ~/rpmbuild/SPECS/nikos.spec &&
  rpmbuild -ba ~/rpmbuild/SPECS/nikos.spec
"
```
