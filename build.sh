#!/bin/bash
# Compile dans dist/StorageNX. devkitPro refuse les chemins avec espaces : on compile dans une copie.
set -e
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
cd "$(dirname "$0")"
W=${WORK:-$(mktemp -d)/StorageNX}; mkdir -p "$W"
cp -Rp Makefile StorageNX.jpg romfs source tests "$W/"
make -C "$W" -j4
mkdir -p dist/StorageNX; cp "$W/StorageNX.nro" dist/StorageNX/
cp LICENSE THIRD-PARTY-LICENSES.txt dist/StorageNX/
if command -v zip >/dev/null; then (cd dist && zip -qrX -FS StorageNX.zip StorageNX -x '*.DS_Store'); fi
