#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1
output=$2
IFS=$'\t' read -r _ digest _ _ < <(grep -m1 $'^vecx\t' "$kit/licenses/beta2-sources.tsv")
printf '%s  %s\n' "$digest" "$source" | sha256sum -c -
mkdir "$output"
# Exclude all three BIOS variants, their generated headers and the ROM dump.
tar -xzf "$source" --strip-components=1 -C "$output" --exclude='*/bios' --exclude='*/rom.dat'
patch --batch --fuzz=0 -p1 -d "$output" < "$kit/scripts/patches/vecx-external-bios.patch"
