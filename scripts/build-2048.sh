#!/usr/bin/env bash
# Build the pinned 2048 core using Flip's existing ARMv5 toolchain.
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1
zig=$(realpath "$2")
output=$3
bash "$kit/scripts/prepare-2048.sh" "$source" "$output"
make -C "$output" -f Makefile.libretro -j"${JOBS:-4}" platform=miyoo \
    CC="$zig cc -target arm-linux-musleabi -mcpu=arm926ej_s" \
    AR="$zig ar" LDFLAGS='-s -Wl,--gc-sections -Wl,--no-undefined' GIT_VERSION='" 331c1de"'
[[ -f "$output/2048_libretro.so" ]]
# Verify the linked bytes, not only the patched include path.
python3 - "$source" "$kit/src/file-font.h" "$output/2048_libretro.so" <<'PY'
import re
import sys
import tarfile
from pathlib import Path

archive, replacement, binary = map(Path, sys.argv[1:])
with tarfile.open(archive, 'r:gz') as tar:
    original = next(m for m in tar if m.name.endswith('/noncairo/font2.c'))
    old = bytes(int(v, 16) for v in re.findall(rb'0x([0-9a-fA-F]{2})\b', tar.extractfile(original).read()))
new = bytes(map(int, re.findall(r'\b\d+\b', replacement.read_text().split('= {', 1)[1])))
elf = binary.read_bytes()
if len(old) != 2048 or old in elf or len(new) != 570 or new not in elf:
    raise SystemExit('2048 font binary verification failed')
print('2048 font verification passed')
PY
