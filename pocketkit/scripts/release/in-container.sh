#!/bin/bash
# Run by build-linux.sh inside ubuntu:22.04, the repository at /src: the build tools, Node from
# nodejs.org (checked against its SHA256SUMS), then build_native.py, npm test with the new tools, npm pack.
set -euo pipefail
ARCH=$1
NODE=v22.22.0
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq gcc g++ make perl cmake python3 curl xz-utils ca-certificates git binutils \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxfixes-dev libasound2-dev libpulse-dev >/dev/null
cd /tmp
curl -fsSLO "https://nodejs.org/dist/$NODE/node-$NODE-linux-$ARCH.tar.xz"
curl -fsSLO "https://nodejs.org/dist/$NODE/SHASUMS256.txt"
grep " node-$NODE-linux-$ARCH.tar.xz\$" SHASUMS256.txt | sha256sum -c -
tar xJf "node-$NODE-linux-$ARCH.tar.xz" -C /usr/local --strip-components=1
echo "glibc: $(ldd --version | head -1)  node: $(node --version)"
cd /src
python3 pocketkit/scripts/build_native.py
node pocketkit/scripts/platforms.mjs
B=/src/pocketkit/npm/linux-$ARCH/bin
export PATH=$B:$PATH POCKET_PKFORTH=$B/pkforth POCKET_Z80ASM=$B/z88dk-z80asm POCKET_RT850=$B/rt850
cd /src/pocketkit && npm install --no-audit --no-fund && npm test
cd "/src/pocketkit/npm/linux-$ARCH" && npm pack
echo "the newest glibc each tool needs (none: static):"
for f in "$B"/*; do [ -x "$f" ] && echo "  $(basename "$f"): $(objdump -T "$f" 2>/dev/null | grep -o 'GLIBC_[0-9.]*' | sort -V | tail -1)"; done
