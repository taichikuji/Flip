#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1
zig=$(realpath "$2")
output=$3
bash "$kit/scripts/prepare-race.sh" "$source" "$output"
make -C "$output" -j"${JOBS:-4}" platform=miyoo \
    CC="$zig cc -target arm-linux-musleabi -mcpu=arm926ej_s" \
    CXX="$zig c++ -target arm-linux-musleabi -mcpu=arm926ej_s" \
    AR="$zig ar" LDFLAGS='-s -Wl,--gc-sections -Wl,--no-undefined' GIT_VERSION='" f65011e"'
python3 - "$source" "$output/race_libretro.so" <<'PY'
import sys, tarfile
from pathlib import Path
binary = Path(sys.argv[2]).read_bytes()
with tarfile.open(sys.argv[1]) as archive:
    found = [m for m in archive if m.isfile() and m.name.endswith('/koyote.bin')]
    if len(found) != 1 or found[0].size != 12288 or archive.extractfile(found[0]).read() in binary:
        raise SystemExit('RACE snapshot removal verification failed')
print('RACE snapshot removal verified')
PY
