#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1
zig=$(realpath "$2")
output=$3
bash "$kit/scripts/prepare-cap32.sh" "$source" "$output"
make -C "$output" -j"${JOBS:-4}" platform=miyoo \
    CC="$zig cc -target arm-linux-musleabi -mcpu=arm926ej_s" \
    AR="$zig ar" LDFLAGS='-s -Wl,--gc-sections -Wl,--no-undefined' GIT_VERSION='" 4a071f2"'
python3 - "$source" "$output/cap32_libretro.so" "$kit/scripts" <<'PY'
import sys, tarfile
from pathlib import Path
sys.path.insert(0, sys.argv[3])
from importlib import import_module
prepare = import_module("prepare-cap32")
binary = Path(sys.argv[2]).read_bytes()
with tarfile.open(sys.argv[1]) as archive:
    count = 0
    for member in archive:
        if '/cap32/rom/' not in member.name or not member.name.endswith('.h'):
            continue
        source = archive.extractfile(member).read().decode()
        for match in prepare.pattern.finditer(source):
            rom = prepare.payload(match.group(4))
            if not rom or rom in binary:
                raise SystemExit('Cap32 firmware removal verification failed')
            count += 1
    assert count == 8
print('Cap32 firmware removal verified')
PY
