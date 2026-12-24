#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
key=$1 source=$2 zig=$(realpath "$3") output=$4
bash "$kit/scripts/prepare-core-repair.sh" "$key" "$source" "$output"
export SOURCE_DATE_EPOCH=1703980800
if [[ $key == numero || $key == mame2000 || $key == prboom || $key == tyrquake ]]; then
    # Match the ARMv5 GCC ABI for C++ and the legacy MAME assembly cores.
    sdk=armv5-eabi--musl--stable-2024.05-1.tar.xz
    archive="$(dirname -- "$source")/$sdk"
    printf '%s  %s\n' 9825d9a4515a92d2251aab3228ddbb6258440b0f952b95fcaa94653a4b29c71a "$archive" | sha256sum -c -
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
    tar -xJf "$archive" --strip-components=1 -C "$work"
    (cd "$work" && ./relocate-sdk.sh)
    cross=$work/bin/arm-buildroot-linux-musleabi-
    options=()
    if [[ $key == mame2000 ]]; then options+=(ARM=1 USE_CYCLONE=1 USE_DRZ80=1); fi
    make -C "$output" -j"${JOBS:-4}" platform=miyoo fpic=-fPIC "${options[@]}" \
        CC="${cross}gcc" CXX="${cross}g++" AR="${cross}ar" \
        LDFLAGS='-static-libstdc++ -static-libgcc -Wl,--gc-sections -Wl,--no-undefined'
    "${cross}strip" --strip-unneeded "$output/${key}_libretro.so"
else
    cc="$zig cc -target arm-linux-musleabi -mcpu=arm926ej_s"
    # Environment assignment lets Jump 'n Bump append its own -shared flags.
    LDFLAGS='-s -Wl,--gc-sections -Wl,--no-undefined' \
        make -C "$output" -j"${JOBS:-4}" platform=miyoo CC="$cc" CXX="$cc" AR="$zig ar"
fi
test -s "$output/${key}_libretro.so"
