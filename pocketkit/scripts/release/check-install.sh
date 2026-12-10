#!/bin/bash
# Install @pocketkit/cli as a user would, in a clean Debian 12 container, and build and test a project
# in each language.
#   check-install.sh ARCH ROMS DIR    the tarballs in DIR (pocketkit-cli-*.tgz and pocketkit-linux-ARCH-*.tgz)
#   check-install.sh ARCH ROMS npm    from the npm registry (npx @pocketkit/cli@<version>)
# ARCH: x64 or arm64. ROMS: a folder with the ROM image (base.bin, rom00.bin...), used as POCKET_ROMS.
set -euo pipefail
ARCH=${1:?usage: check-install.sh x64|arm64 ROMS DIR|npm}; ROMS=$(cd "${2:?ROMS}" && pwd); FROM=${3:?DIR or npm}
case $ARCH in x64) PLATFORM=linux/amd64 ;; arm64) PLATFORM=linux/arm64 ;; *) echo "x64 or arm64" >&2; exit 2 ;; esac
VERSION=$(sed -n 's/^  "version": "\(.*\)",$/\1/p' "$(dirname "$0")/../../package.json")   # no Node needed on the host
if [ "$FROM" = npm ]; then MOUNT=$ROMS; INSTALL="true"; P="npx -y @pocketkit/cli@$VERSION"
else MOUNT=$(cd "$FROM" && pwd); INSTALL="cd /tmp/app && npm init -y >/dev/null && npm install --no-audit --no-fund /pkgs/pocketkit-cli-$VERSION.tgz /pkgs/pocketkit-linux-$ARCH-$VERSION.tgz"; P=/tmp/app/node_modules/.bin/pocket; fi
docker run --rm --platform "$PLATFORM" -v "$ROMS":/roms:ro -v "$MOUNT":/pkgs:ro -e POCKET_ROMS=/roms node:22-bookworm-slim bash -c "
set -eo pipefail; mkdir -p /tmp/app /tmp/work; $INSTALL >/dev/null; cd /tmp/work
$P doctor | grep -E 'tools package|^ok|^--' || true
for l in forth asm basic; do $P new p\$l --lang \$l >/dev/null; (cd p\$l && echo \"== \$l: \$($P build | head -1)\" && $P test | tail -1); done"
