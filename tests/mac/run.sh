#!/bin/bash
# Lance les tests sur Mac. Images de l'interface dans le dossier donné en argument.
# MAIN=screenshots refait à la place les captures du README.
set -e
cd "$(dirname "$0")/../.."
python3 tests/lang.py
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
OUT=${1:-$W/img}; mkdir -p "$OUT" "$W/sd"
for f in source/app source/core/fsops source/core/titles source/core/finder source/core/corrupt source/core/image source/core/lang tests/mac/gfx_mac tests/mac/${MAIN:-main}; do
  clang++ -std=gnu++20 -g -O1 -Wall -fsanitize=${SAN:-address,undefined} -fno-sanitize-recover=all -Isource/core -Itests -c $f.cpp -o "$W/$(basename $f).o" & P="$P $!"
done
for p in $P; do wait $p; done
clang++ -fsanitize=${SAN:-address,undefined} "$W"/*.o -lz -framework ApplicationServices -o "$W/test"
N="$PWD/dist/StorageNX/StorageNX.nro"
if [ -f "$N" ]; then "$W/test" "$W/sd" "$OUT" "$N"; else "$W/test" "$W/sd" "$OUT"; fi
