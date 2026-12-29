#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1 output=$2
IFS=$'\t' read -r _ digest _ _ < <(grep -m1 $'^picodrive\t' "$kit/licenses/beta2-sources.tsv")
printf '%s  %s\n' "$digest" "$source" | sha256sum -c -
mkdir "$output"
tar -xzf "$source" --strip-components=1 -C "$output" --exclude='*/cpu/DrZ80' --exclude='*/cpu/drz80' --exclude='*.o' --exclude='*.bin'
while IFS=$'\t' read -r _ path _ revision notice; do
    archive="$(dirname -- "$source")/$revision.tar.gz"
    IFS=$'\t' read -r _ _ hash _ < <(grep -m1 "^picodrive"$'\t'"$revision.tar.gz"$'\t' "$kit/scripts/source-built-extras.tsv")
    printf '%s  %s\n' "$hash" "$archive" | sha256sum -c -
    mkdir -p "$output/$path"
    tar -xzf "$archive" --strip-components=1 -C "$output/$path" --exclude='*.o' --exclude='*.bin'
    test -s "$output/$path/$notice"
done < <(grep $'^picodrive\t' "$kit/licenses/beta2-gitlinks.tsv")
