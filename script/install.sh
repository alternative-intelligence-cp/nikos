#!/usr/bin/env bash
# =============================================================================
# NIKOS installer for Ubuntu 24.04
# =============================================================================
# Installs the LLVM 20 toolchain from https://apt.llvm.org and the NIKOS
# Debian package of the latest GitHub release.
#
# Usage: sudo bash install.sh [--tag vX.Y.Z]
#
#   curl -sSfL https://raw.githubusercontent.com/alternative-intelligence-cp/nikos/main/script/install.sh | sudo bash
#
# The package installs NIKOS under /opt/nikos and links the tools into
# /usr/bin. To build from source, or for other distributions, see
# https://github.com/alternative-intelligence-cp/nikos#building-from-source
# =============================================================================
set -euo pipefail

REPO="alternative-intelligence-cp/nikos"
TAG=""

usage() {
  echo "usage: sudo bash install.sh [--tag vX.Y.Z]"
  echo "  --tag vX.Y.Z  install the given release instead of the latest one"
}

while [ $# -gt 0 ]; do
  case "$1" in
    --tag) [ $# -ge 2 ] || { usage >&2; exit 1; }; TAG="$2"; shift 2 ;;
    --tag=*) TAG="${1#--tag=}"; shift ;;
    -h|--help) usage; exit 0 ;;
    *) echo "error: unknown option $1" >&2; usage >&2; exit 1 ;;
  esac
done

if [ "$(id -u)" -ne 0 ]; then
  echo "error: please run this script as root (sudo)" >&2
  exit 1
fi

if [ -r /etc/os-release ]; then
  . /etc/os-release
fi
if [ "${ID:-}" != "ubuntu" ] || [ "${VERSION_ID:-}" != "24.04" ]; then
  echo "error: the NIKOS package is built for Ubuntu 24.04 (found ${PRETTY_NAME:-an unknown system})." >&2
  echo "See https://github.com/${REPO}#building-from-source to build from source." >&2
  exit 1
fi

export DEBIAN_FRONTEND=noninteractive
echo "Installing the prerequisites"
apt-get update
apt-get install --yes --no-install-recommends ca-certificates curl gnupg wget

echo "Adding the LLVM 20 apt repository"
wget -qO- https://apt.llvm.org/llvm-snapshot.gpg.key | gpg --dearmor --yes -o /usr/share/keyrings/llvm-archive-keyring.gpg
echo "deb [signed-by=/usr/share/keyrings/llvm-archive-keyring.gpg] http://apt.llvm.org/${VERSION_CODENAME}/ llvm-toolchain-${VERSION_CODENAME}-20 main" > /etc/apt/sources.list.d/llvm-20.list
apt-get update

if [ -z "${TAG}" ]; then
  TAG="$(curl -sSfL "https://api.github.com/repos/${REPO}/releases/latest" | sed -nE 's/.*"tag_name": *"([^"]+)".*/\1/p' | head -1)"
  if [ -z "${TAG}" ]; then
    echo "error: could not determine the latest release of ${REPO}" >&2
    exit 1
  fi
fi

DEB="nikos_${TAG#v}_amd64.deb"
URL="https://github.com/${REPO}/releases/download/${TAG}/${DEB}"
TMP="$(mktemp -d)"
trap 'rm -rf "${TMP}"' EXIT

echo "Downloading ${URL}"
wget -qO "${TMP}/${DEB}" "${URL}"

echo "Installing NIKOS ${TAG}"
apt-get install --yes "${TMP}/${DEB}"

echo "NIKOS ${TAG} is installed. Run 'ikos --help' to get started."
