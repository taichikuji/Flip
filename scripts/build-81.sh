#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1
# The C++ core needs the pinned ARMv5 musl GCC runtime; Zig's libc++
# uses atomic intrinsics that are unavailable on ARM926.
output=$3
sdk=armv5-eabi--musl--stable-2024.05-1.tar.xz
archive="$(dirname -- "$source")/$sdk"
printf '%s  %s\n' 9825d9a4515a92d2251aab3228ddbb6258440b0f952b95fcaa94653a4b29c71a "$archive" | sha256sum -c -
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
tar -xJf "$archive" --strip-components=1 -C "$work"
(cd "$work" && ./relocate-sdk.sh)
cross=$work/bin/arm-buildroot-linux-musleabi-
bash "$kit/scripts/prepare-81.sh" "$source" "$output"
make -C "$output" -f Makefile.libretro -j"${JOBS:-4}" platform=miyoo \
    CC="${cross}gcc -march=armv5te -mtune=arm926ej-s" \
    CC_AS="${cross}gcc" CXX="${cross}g++ -march=armv5te -mtune=arm926ej-s -std=gnu++14" \
    AR="${cross}ar" LDFLAGS='-static-libstdc++ -static-libgcc -Wl,--gc-sections -Wl,--no-undefined'
"${cross}strip" --strip-unneeded "$output/81_libretro.so"
python3 - "$source" "$output/81_libretro.so" <<'PY'
import sys, tarfile
from pathlib import Path
binary = Path(sys.argv[2]).read_bytes()
with tarfile.open(sys.argv[1]) as archive:
    found = [m for m in archive if m.isfile() and
             (('/bin/ROM/' in m.name and m.name.endswith('.rom')) or
              ('/src/snaps/' in m.name and m.name.endswith('.z81')))]
    if len(found) != 4 or any(archive.extractfile(m).read() in binary for m in found):
        raise SystemExit('EightyOne firmware/snapshot removal verification failed')
print('EightyOne firmware/snapshot removal verified')
PY
