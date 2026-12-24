#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1
output=$2
IFS=$'\t' read -r _ digest _ _ < <(grep -m1 $'^race\t' "$kit/licenses/beta2-sources.tsv")
printf '%s  %s\n' "$digest" "$source" | sha256sum -c -
mkdir "$output"
tar -xzf "$source" --strip-components=1 -C "$output" --exclude='*/koyote.bin' --exclude='*/koyote_bin.h'
patch --batch --fuzz=0 -p1 -d "$output" < "$kit/scripts/patches/race-external-snapshot.patch"
