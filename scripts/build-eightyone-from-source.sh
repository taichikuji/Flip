#!/usr/bin/env bash
# Build the ARM core with external ZX81 firmware. Does not publish or edit an image.
set -euo pipefail

if [[ $# != 1 || -e $1 || -L $1 || ! -d $(dirname -- "$1") ]]; then
    echo "Usage: $0 NEW-OUTPUT-DIRECTORY" >&2
    exit 2
fi
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
unset CFLAGS CPPFLAGS CXXFLAGS LDFLAGS CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH MAKEFLAGS MFLAGS
export LC_ALL=C SOURCE_DATE_EPOCH=1703980800
sdk=armv5-eabi--musl--stable-2024.05-1.tar.xz
fetch() {
    local file=$1 url=$2 hash=$3
    if [[ -n ${FLIP_GAMES_CACHE:-} && -f $FLIP_GAMES_CACHE/$file ]]; then
        cp -- "$FLIP_GAMES_CACHE/$file" "$work/$file"
    else
        curl -fsSL --retry 2 --connect-timeout 20 --max-time 300 --output "$work/$file" -- "$url"
    fi
    printf '%s  %s\n' "$hash" "$work/$file" | sha256sum -c -
}
IFS=$'\t' read -r _ digest url _ < <(grep -m1 $'^81\t' "$kit/licenses/beta2-sources.tsv")
fetch eightyone.tar.gz "$url" "$digest"
fetch "$sdk" "https://toolchains.bootlin.com/downloads/releases/toolchains/armv5-eabi/tarballs/$sdk" \
    9825d9a4515a92d2251aab3228ddbb6258440b0f952b95fcaa94653a4b29c71a
mkdir "$work/src" "$work/sdk"
tar xzf "$work/eightyone.tar.gz" --strip-components=1 -C "$work/src" \
    --exclude='*/bin/ROM/*'
tar xJf "$work/$sdk" --strip-components=1 -C "$work/sdk"
(cd "$work/sdk" && ./relocate-sdk.sh)
cross=$work/sdk/bin/arm-buildroot-linux-musleabi-
# Normalize legacy DOS line endings before applying this exact-revision patch.
sed -i 's/[[:blank:]\r]*$//' "$work/src/"{81/zx81/snap.c,src/libretro.cpp,build/Makefile.common,Makefile.libretro}
patch --batch --fuzz=0 -p1 -d "$work/src" < "$kit/scripts/patches/eightyone/0001-load-user-firmware.patch"
make -C "$work/src" -j"${JOBS:-$(nproc)}" platform=miyoo \
    CC="${cross}gcc -ffile-prefix-map=$work=/build/flip-eightyone" \
    CXX="${cross}g++ -ffile-prefix-map=$work=/build/flip-eightyone" AR="${cross}ar"
"${cross}strip" --strip-unneeded "$work/src/81_libretro.so"
mkdir -- "$1"
install -m 0644 "$work/src/81_libretro.so" "$work/src/LICENSE" "$1"
(cd "$1" && sha256sum 81_libretro.so LICENSE > SHA256SUMS)
