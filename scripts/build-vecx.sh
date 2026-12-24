#!/usr/bin/env bash
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
source=$1
zig=$(realpath "$2")
output=$3
bash "$kit/scripts/prepare-vecx.sh" "$source" "$output"
# Software rendering, normal V90 geometry and soft-float ARM926. Use
# generic make profile to avoid GCC-only flags from the old Miyoo SDK.
CFLAGS='-DRETROFW -Os' make -C "$output" -f Makefile.libretro -j"${JOBS:-4}" \
    platform=unix HAS_GPU=0 CC="$zig cc -target arm-linux-musleabi -mcpu=arm926ej_s" \
    AR="$zig ar" LDFLAGS='-s -lm -Wl,--gc-sections -Wl,--no-undefined' GIT_VERSION='" a401c26"'
# Require that none of the complete original or modified BIOS dumps is linked.
python3 - "$source" "$output/vecx_libretro.so" <<'PY'
import sys, tarfile
from pathlib import Path
binary = Path(sys.argv[2]).read_bytes()
with tarfile.open(sys.argv[1]) as archive:
    found = [m for m in archive if m.isfile() and m.size == 8192 and
             (m.name.endswith('/rom.dat') or '/bios/' in m.name and m.name.endswith('.bin'))]
    if len(found) != 4 or any(archive.extractfile(m).read() in binary for m in found):
        raise SystemExit('vecx firmware removal verification failed')
print('vecx firmware removal verified')
PY
