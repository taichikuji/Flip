#!/usr/bin/env bash
# Prepare exactly the non-Cairo source used by the V90 build.
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1
output=$2
IFS=$'\t' read -r _ digest _ _ < <(grep -m1 $'^2048\t' "$kit/licenses/beta2-sources.tsv")
printf '%s  %s\n' "$digest" "$source" | sha256sum -c -
mkdir "$output"
tar -xzf "$source" --strip-components=1 -C "$output" \
    --exclude='*/cairo' --exclude='*/pixman' --exclude='*/game_cairo.c' --exclude='*/jni'
python3 "$kit/scripts/prepare-2048.py" "$output"
