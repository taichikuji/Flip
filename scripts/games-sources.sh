#!/usr/bin/env bash
# Stage the upstream trees and the exact Beta 2 Buildroot recipes offline.
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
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
fetch_tree libretro/gambatte-libretro 40d0d7ac4e11b5c2d1feac2ce96e4d824c248985 \
    ad4ba3157cb2fe494f3db0f8f1165ddd2be9d308d33a32b4d406ddeb0802c464 Gambatte
cmp Gambatte/COPYING "$kit/licenses/Gambatte-COPYING.txt"
rev=fc489c06805c6e818c30a2e19664a2a6246d7f3e
git init -q recipes
git -C recipes fetch -q --depth=1 https://github.com/MiyooCFW/buildroot.git "$rev"
# The full upstream board tree contains nine game ROMs. Export just the
# build inputs, without those files, even in the local working copy.
git -C recipes archive "$rev" -- . ':(exclude)board/miyoo/main/roms' | tar -xf - -C recipes
for patchfile in recipes/package/retroarch/*.patch; do
    patch --fuzz=0 -p1 -d RetroArch <"$patchfile"
done
cmp Gearboy/LICENSE RetroArch/COPYING
cmp Gearboy/LICENSE "$kit/licenses/RetroArch-GPL-3.0.txt"
# Keep the raw downloads private. Stage only material for the Miyoo targets.
tar --exclude=.git --exclude=__pycache__ --exclude='*.orig' --exclude='*.exe' --exclude='*.dll' \
    --exclude='*.a' --exclude='*.so' --exclude='*.lib' --exclude='*.zip' \
    --exclude=RetroArch/pkg --exclude=RetroArch/wii --exclude=RetroArch/vita \
    --exclude=RetroArch/media --exclude=RetroArch/gfx/drivers_font_renderer/bitmap.bin \
    -czf Games-inputs.tar.gz recipes RetroArch Gambatte Gearboy/{LICENSE,README.md,src,platforms/libretro} \
    -C "$kit" licenses scripts rootfs/etc/flip-game rootfs/etc/retroarch.cfg build.sh
if tar tzf Games-inputs.tar.gz | grep -Ei '(^|/)roms/|[.](gb|gbc|gba|nes|rom|exe|so|dll|zip)$'; then
    echo 'Unexpected game or binary payload in Games inputs' >&2
    exit 1
fi
sha256sum *.tar.gz >SHA256SUMS
