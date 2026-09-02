%global nikos_prefix /opt/nikos

Name:           nikos
Version:        2.4.0
Release:        1%{?dist}
Summary:        Static analyzer for C and C++ based on abstract interpretation (LLVM 20)

License:        NOSA 1.3
URL:            https://github.com/alternative-intelligence-cp/nikos
Source0:        https://github.com/alternative-intelligence-cp/nikos/archive/v%{version}/%{name}-%{version}.tar.gz

BuildRequires:  cmake >= 3.14
BuildRequires:  gcc-c++
BuildRequires:  llvm-devel >= 20
BuildRequires:  clang-devel >= 20
BuildRequires:  boost-devel >= 1.55
BuildRequires:  json-devel >= 3.2.0
BuildRequires:  gmp-devel
BuildRequires:  sqlite-devel
BuildRequires:  tbb-devel
BuildRequires:  libedit-devel
BuildRequires:  zlib-devel
BuildRequires:  python3

Requires:       boost-filesystem
Requires:       boost-thread
Requires:       gmp
Requires:       gmp-c++
Requires:       sqlite-libs
Requires:       tbb
Requires:       zlib
Requires:       libzstd
Requires:       python3
Requires:       clang >= 20
Requires:       llvm >= 20

%description
NIKOS is a static analyzer for C and C++ programs based on abstract
interpretation. It is a fork of NASA's IKOS ported to LLVM 20.

It checks for buffer overflows, null pointer dereferences, divisions by zero,
integer overflows, uses of uninitialized variables, double frees and other
memory errors, and provides taint, concurrency, use-after-free and
use-after-move checkers. The optional APRON relational abstract domains are
enabled by building with -DAPRON_ROOT=/path/to/apron.

NIKOS is installed under %{nikos_prefix}; the tools are linked into %{_bindir}.

%prep
%autosetup

%build
%cmake \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=%{nikos_prefix} \
    -DLLVM_CONFIG_EXECUTABLE=%{_bindir}/llvm-config
%cmake_build

%install
%cmake_install
mkdir -p %{buildroot}%{_bindir}
for tool in %{buildroot}%{nikos_prefix}/bin/*; do
    ln -s %{nikos_prefix}/bin/$(basename "$tool") %{buildroot}%{_bindir}/$(basename "$tool")
done

%files
%license LICENSE.txt
%doc README.md CHANGELOG.md TROUBLESHOOTING.md
%{nikos_prefix}/
%{_bindir}/ikos*

%changelog
* Wed Sep 02 2026 Alternative Intelligence - 2.4.0-1
- Update to version 2.4.0: install under /opt/nikos with links in /usr/bin
