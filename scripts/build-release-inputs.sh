#!/usr/bin/env bash
# Build a full candidate and collect its source inputs locally. Never publish.
set -euo pipefail
[[ $# == 1 ]] || { echo "Usage: $0 NEW-OUTPUT-DIRECTORY" >&2; exit 2; }
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
[[ -z $(git -C "$kit" status --porcelain --untracked-files=normal) ]] || {
    echo 'Start from a clean committed checkout' >&2; exit 2;
}
out=$(realpath -m -- "$1")
mkdir "$out"
mkdir "$out/work"
python3 "$kit/scripts/stage-bundle-sources.py" "$out/core-inputs"
TMPDIR="$out/work" FLIP_SOURCE_INPUTS="$out/core-inputs" \
    "$kit/build.sh" --bundle --keep-work "$out/Flip-v90.img"
work=("$out/work/flip-build."*)
[[ ${#work[@]} == 1 && -d ${work[0]} ]]
bash "$kit/scripts/stage-runtime-sources.sh" "${work[0]}" "$out/runtime-inputs"
cmp "$out/Flip-v90.img.binaries" "$out/runtime-inputs/binaries.sha256"
python3 "$kit/scripts/index-bundle-sources.py" "$out/Flip-v90.img.binaries" "$out/binary-sources.tsv"
# Retain the source inputs and exact build workspace for the subsequent
# release validation; neither directory is a public release asset.
printf 'Candidate and source inputs staged in %s\n' "$out"
