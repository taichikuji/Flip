#!/usr/bin/env bash
# Stage the two upstream trees and the exact Beta 2 Buildroot recipes offline.
set -euo pipefail
out=${1:?new output directory required}
mkdir "$out"
cd "$out"
fetch_tree() {
    local package=$1 revision=$2 sha=$3 target=$4
    curl -fsSL --retry 2 "https://codeload.github.com/$package/tar.gz/$revision" -o "$target.tar.gz"
    echo "$sha  $target.tar.gz" | sha256sum -c -
    mkdir "$target"
    tar xzf "$target.tar.gz" --strip-components=1 -C "$target"
}
fetch_tree libretro/RetroArch 35e140ae0840b702a166ab5f1e35be32d065d6b5 \
    799a39a922cdf69cfafe0eeafd41cf834403e20618c0779418385030344fa1c2 RetroArch
fetch_tree drhelius/Gearboy 49438e4f90de9203615aeba2a0ef6362fe8144d9 \
    1c957fbb04520afd443f7297b0aa889e042e6dff17fb14a66ef6276d826355bd Gearboy
rev=fc489c06805c6e818c30a2e19664a2a6246d7f3e
git init -q recipes
git -C recipes fetch -q --depth=1 https://github.com/MiyooCFW/buildroot.git "$rev"
git -C recipes checkout -q --detach "$rev"
git -C recipes archive --prefix=buildroot/ "$rev" | gzip -n >buildroot.tar.gz
for patchfile in recipes/package/retroarch/*.patch; do
    patch --fuzz=0 -p1 -d RetroArch <"$patchfile"
done
cmp Gearboy/LICENSE RetroArch/COPYING
sha256sum *.tar.gz >SHA256SUMS
