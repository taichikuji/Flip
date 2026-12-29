#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1 output=$3
bash "$kit/scripts/prepare-picodrive.sh" "$source" "$output"
archive="$(dirname -- "$source")/armv5-eabi--musl--stable-2024.05-1.tar.xz"
printf '%s  %s\n' 9825d9a4515a92d2251aab3228ddbb6258440b0f952b95fcaa94653a4b29c71a "$archive" | sha256sum -c -
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
tar -xJf "$archive" --strip-components=1 -C "$work"
(cd "$work" && ./relocate-sdk.sh)
cross=$work/bin/arm-buildroot-linux-musleabi-
# Cyclone's code generator is a host executable, not an ARM target.
CC=gcc CXX=g++ CFLAGS=-O2 CXXFLAGS=-O2 make -C "$output/cpu/cyclone" -j"${JOBS:-4}" \
    CONFIG_FILE=../cyclone_config.h HAVE_ARMv6=0
make -C "$output" -f Makefile.libretro -j"${JOBS:-4}" platform=miyoo \
    CC="${cross}gcc" CXX="${cross}g++" AR="${cross}ar" \
    use_cyclone=1 use_drz80=0 use_cz80=1 GIT_REVISION=-019421c
"${cross}strip" --strip-unneeded "$output/picodrive_libretro.so"
test -s "$output/picodrive_libretro.so"
