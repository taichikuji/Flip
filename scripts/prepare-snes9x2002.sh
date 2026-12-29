#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1 output=$2
IFS=$'\t' read -r _ digest _ _ < <(grep -m1 $'^snes9x2002\t' "$kit/licenses/beta2-sources.tsv")
printf '%s  %s\n' "$digest" "$source" | sha256sum -c -
mkdir "$output"
tar -xzf "$source" --strip-components=1 -C "$output" --exclude='*/dsp1emu_fixed.c'
while IFS=$'\t' read -r _ file hash _; do
    input="$(dirname -- "$source")/$file"
    printf '%s  %s\n' "$hash" "$input" | sha256sum -c -
    cp "$input" "$output/$file"
done < <(grep $'^snes9x2002\t' "$kit/scripts/source-built-extras.tsv")
python3 "$kit/scripts/prepare-snes9x2002.py" "$output"
