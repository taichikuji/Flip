#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1
zig=$(realpath "$2")
output=$3
bash "$kit/scripts/prepare-theodore.sh" "$source" "$output"
make -C "$output" -j"${JOBS:-4}" platform=miyoo \
    CC="$zig cc -target arm-linux-musleabi -mcpu=arm926ej_s" \
    AR="$zig ar" LDFLAGS='-s -Wl,--gc-sections -Wl,--no-undefined' GIT_VERSION=7889613
python3 - "$source" "$output/theodore_libretro.so" <<'PY'
import re, sys, tarfile
from pathlib import Path
binary = Path(sys.argv[2]).read_bytes()
with tarfile.open(sys.argv[1]) as archive:
    count = 0
    for member in archive:
        if '/src/rom/' not in member.name or not member.name.endswith('.inc'):
            continue
        source = archive.extractfile(member).read().decode()
        for array in re.findall(r'char \w+_rom\[\]\s*=\s*\{(.*?)\};', source, re.S):
            rom = bytes(int(x, 16) for x in re.findall(r'0x[0-9a-fA-F]{2}\b', array))
            if not rom or rom in binary:
                raise SystemExit('Theodore firmware removal verification failed')
            count += 1
    assert count == 18
print('Theodore firmware removal verified')
PY
