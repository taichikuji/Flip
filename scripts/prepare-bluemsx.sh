#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1 output=$2
IFS=$'\t' read -r _ digest _ _ < <(grep -m1 $'^bluemsx\t' "$kit/licenses/beta2-sources.tsv")
printf '%s  %s\n' "$digest" "$source" | sha256sum -c -
mkdir "$output"
# Machine/BIOS files and recorded cartridge samples are user-provided.
tar -xzf "$source" --strip-components=1 -C "$output" --exclude='*/system' \
    --exclude='*/PlayballSamples.h' --exclude='*/NettouYakyuuSamples.h' \
    --exclude='*/VLM5030VoiceData.h'
patch --batch --fuzz=0 -p1 -d "$output" < "$kit/scripts/patches/bluemsx-external-samples.patch"
