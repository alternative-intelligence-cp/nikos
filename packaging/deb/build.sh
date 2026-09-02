#!/usr/bin/env bash
# =============================================================================
# Build a Debian package of NIKOS
# =============================================================================
# Usage: bash packaging/deb/build.sh [version]
#
# The version defaults to the project version in CMakeLists.txt. The package
# installs NIKOS under /opt/nikos and links the tools into /usr/bin. It is
# built and tested on Ubuntu 24.04, and depends on the clang-20 and llvm-20
# packages of https://apt.llvm.org.
#
# Output: packaging/nikos_<version>_amd64.deb
# =============================================================================
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PROJECT_VERSION="$(sed -nE 's/^\s*VERSION\s+([0-9.]+).*/\1/p' "${REPO_ROOT}/CMakeLists.txt" | head -1)"
VERSION="${1:-${PROJECT_VERSION}}"
VERSION="${VERSION#v}"
ARCH="amd64"
INSTALL_PREFIX="/opt/nikos"
BUILD_DIR="${REPO_ROOT}/build-deb"
STAGING="${REPO_ROOT}/packaging/deb/staging"
OUTPUT="${REPO_ROOT}/packaging/nikos_${VERSION}_${ARCH}.deb"

GREEN='\033[0;32m'; RED='\033[0;31m'; RESET='\033[0m'
info()  { echo -e "${GREEN}[deb]${RESET} $*"; }
error() { echo -e "${RED}[deb] error:${RESET} $*" >&2; exit 1; }

command -v dpkg-deb >/dev/null || error "dpkg-deb not found (apt-get install dpkg-dev)"
command -v cmake >/dev/null || error "cmake not found"
LLVM_CONFIG="${LLVM_CONFIG:-$(command -v llvm-config-20 || command -v /usr/lib/llvm-20/bin/llvm-config || command -v llvm-config || true)}"
[ -n "${LLVM_CONFIG}" ] || error "llvm-config not found (apt-get install llvm-20-dev)"

info "Configuring NIKOS ${VERSION} (prefix ${INSTALL_PREFIX}, ${LLVM_CONFIG})"
cmake -S "${REPO_ROOT}" -B "${BUILD_DIR}" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="${INSTALL_PREFIX}" \
  -DLLVM_CONFIG_EXECUTABLE="${LLVM_CONFIG}"

info "Building"
cmake --build "${BUILD_DIR}" -j"$(nproc)"

info "Installing into ${STAGING}"
rm -rf "${STAGING}"
mkdir -p "${STAGING}"
DESTDIR="${STAGING}" cmake --build "${BUILD_DIR}" --target install

info "Linking the tools into /usr/bin"
mkdir -p "${STAGING}/usr/bin"
for tool in "${STAGING}${INSTALL_PREFIX}"/bin/*; do
  name="$(basename "${tool}")"
  ln -s "${INSTALL_PREFIX}/bin/${name}" "${STAGING}/usr/bin/${name}"
done

info "Writing the package metadata"
# The virtual environment is bound to the python interpreter it was created
# with: depend on that exact version.
PYTHON_VERSION="$(sed -nE 's/^version = ([0-9]+\.[0-9]+).*/\1/p' "${STAGING}${INSTALL_PREFIX}/libexec/pyvenv.cfg")"
[ -n "${PYTHON_VERSION}" ] || error "could not determine the python version of the virtual environment"
mkdir -p "${STAGING}/DEBIAN"
sed -e "s/^Version:.*/Version: ${VERSION}/" \
    -e "s/^Installed-Size:.*/Installed-Size: $(du -sk "${STAGING}" | cut -f1)/" \
    -e "s/python3\.[0-9]\+/python${PYTHON_VERSION}/" \
    "${REPO_ROOT}/packaging/deb/DEBIAN/control" > "${STAGING}/DEBIAN/control"

info "Building ${OUTPUT}"
dpkg-deb --build --root-owner-group "${STAGING}" "${OUTPUT}"
info "Done. Install with: sudo apt-get install ${OUTPUT}"
