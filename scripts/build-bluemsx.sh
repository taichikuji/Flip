#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1 output=$3
bash "$kit/scripts/prepare-bluemsx.sh" "$source" "$output"
archive="$(dirname -- "$source")/armv5-eabi--musl--stable-2024.05-1.tar.xz"
printf '%s  %s\n' 9825d9a4515a92d2251aab3228ddbb6258440b0f952b95fcaa94653a4b29c71a "$archive" | sha256sum -c -
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
tar -xJf "$archive" --strip-components=1 -C "$work"
(cd "$work" && ./relocate-sdk.sh)
cross=$work/bin/arm-buildroot-linux-musleabi-
make -C "$output" -j"${JOBS:-4}" platform=miyoo \
    CC="${cross}gcc" CXX="${cross}g++" AR="${cross}ar" CC_AS="${cross}as" \
    LDFLAGS='-static-libstdc++ -static-libgcc -Wl,--gc-sections' GIT_VERSION='" e21bf74"'
"${cross}strip" --strip-unneeded "$output/bluemsx_libretro.so"
test -s "$output/bluemsx_libretro.so"
