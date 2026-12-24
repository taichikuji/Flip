#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1
output=$2
IFS=$'\t' read -r _ digest _ _ < <(grep -m1 $'^cap32\t' "$kit/licenses/beta2-sources.tsv")
printf '%s  %s\n' "$digest" "$source" | sha256sum -c -
mkdir "$output"
tar -xzf "$source" --strip-components=1 -C "$output"
python3 "$kit/scripts/prepare-cap32.py" "$output"
