#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1
output=$2
IFS=$'\t' read -r _ digest _ _ < <(grep -m1 $'^81\t' "$kit/licenses/beta2-sources.tsv")
printf '%s  %s\n' "$digest" "$source" | sha256sum -c -
mkdir "$output"
tar -xzf "$source" --strip-components=1 -C "$output" --exclude='*/bin/ROM/*' --exclude='*/src/snaps/*'
sed -i 's/[[:blank:]\r]*$//' "$output/"{81/zx81/snap.c,src/libretro.cpp,src/coreopt.c,build/Makefile.common,Makefile.libretro}
for patchfile in "$kit/scripts/patches/eightyone/"*.patch; do
    patch --batch --fuzz=0 -p1 -d "$output" < "$patchfile"
done
