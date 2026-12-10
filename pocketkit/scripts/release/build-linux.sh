#!/bin/bash
# Build and test @pocketkit/linux-<arch> in an Ubuntu 22.04 container, so the tools need glibc 2.35 at
# most (a newer build system would raise that). Run it on a copy of the committed tree (git archive):
# the container writes pocketkit/build/ and pocketkit/npm/linux-<arch>/ as root on a Linux host.
#   pocketkit/scripts/release/build-linux.sh x64     # on an x86-64 machine with Docker
#   pocketkit/scripts/release/build-linux.sh arm64   # on an ARM64 machine, or a Mac with Apple Silicon
# Leaves pocketkit/npm/linux-<arch>/pocketkit-linux-<arch>-<version>.tgz.
set -euo pipefail
ARCH=${1:?usage: build-linux.sh x64|arm64}
case $ARCH in x64) PLATFORM=linux/amd64 ;; arm64) PLATFORM=linux/arm64 ;; *) echo "x64 or arm64" >&2; exit 2 ;; esac
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
docker run --rm --platform "$PLATFORM" -v "$ROOT":/src ubuntu:22.04 bash /src/pocketkit/scripts/release/in-container.sh "$ARCH"
# give the files back to the user who ran the script (the container ran as root)
docker run --rm --platform "$PLATFORM" -v "$ROOT":/src ubuntu:22.04 chown -R "$(id -u):$(id -g)" /src/pocketkit
ls -l "$ROOT"/pocketkit/npm/linux-"$ARCH"/*.tgz
