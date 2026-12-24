#!/usr/bin/env bash
# Prepare one exact source revision with a narrowly scoped repair.
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
key=$1 source=$2 output=$3
patchfile="$kit/scripts/patches/$key-repair.patch"
[[ -f "$patchfile" ]]
IFS=$'\t' read -r _ digest _ _ < <(grep -m1 "^$key"$'\t' "$kit/licenses/beta2-sources.tsv")
printf '%s  %s\n' "$digest" "$source" | sha256sum -c -
mkdir "$output"
tar -xzf "$source" --strip-components=1 -C "$output"
if [[ $key == freechaf ]]; then
    # Match the gitlink in beta2-gitlinks.tsv, not current libretro-common.
    IFS=$'\t' read -r _ name hash _ < <(grep -m1 $'^freechaf\t' "$kit/scripts/source-built-extras.tsv")
    archive="$(dirname -- "$source")/$name"
    printf '%s  %s\n' "$hash" "$archive" | sha256sum -c -
    tar -xzf "$archive" --strip-components=1 -C "$output/src/deps/libretro-common"
fi
# Preserve the stock MiyooCFW release's performance settings and defaults.
miyoo="$kit/scripts/patches/miyoo/$key.patch"
if [[ -f "$miyoo" ]]; then
    while IFS= read -r path; do
        sed -i 's/\r$//' "$output/$path"
    done < <(sed -n 's|^--- a/||p' "$miyoo")
    patch --batch --fuzz=0 -p1 -d "$output" < "$miyoo"
fi
while IFS= read -r path; do
    sed -i 's/\r$//' "$output/$path"
done < <(sed -n 's|^--- a/||p' "$patchfile")
patch --batch --fuzz=0 -p1 -d "$output" < "$patchfile"
