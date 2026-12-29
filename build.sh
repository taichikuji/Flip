#!/usr/bin/env bash
set -euo pipefail

usage() {
    printf 'Usage: %s [--keep-work] [--bundle|--candidate] [output.img]\n' "${0##*/}"
    printf 'Tested host: Debian 13 x86-64. No sudo or global package installation.\n'
}

keep=0
bundle=0
candidate=0
output=
for arg in "$@"; do
    case "$arg" in
        --candidate) candidate=1 ;;
        --bundle) bundle=1 ;;
        --keep-work) keep=1 ;;
        -h|--help) usage; exit 0 ;;
        -*) usage >&2; exit 2 ;;
        *) [ -z "$output" ] || { usage >&2; exit 2; }; output=$arg ;;
    esac
done
case "$(uname -s)/$(uname -m)" in
    Linux/x86_64) ;;
    *) printf 'Use an x86-64 Linux host (Debian 13 tested).\n' >&2; exit 2 ;;
esac
if ((bundle && candidate)); then usage >&2; exit 2; fi
export FLIP_CANDIDATE=$candidate
if ((bundle || candidate)); then
    export FLIP_COMPACT=1 FLIP_PARITY=0 FLIP_PANEL_SPLASH=0
fi
case ${FLIP_COMPACT-1} in
    1) ;;
    0) command -v mkswap >/dev/null || { echo "Missing host command: mkswap" >&2; exit 2; } ;;
    *) echo "FLIP_COMPACT must be 0 or 1" >&2; exit 2 ;;
esac
for cmd in curl python3 dpkg-deb sha256sum mktemp tar xz bzip2 make gcc flex bison m4 bc depmod patch; do
    command -v "$cmd" >/dev/null || { printf 'Missing host command: %s\n' "$cmd" >&2; exit 2; }
done
python3 -c 'import sys; sys.exit(sys.version_info < (3, 11))' ||
    { printf 'Python 3.11 or newer is required.\n' >&2; exit 2; }
# Default artifacts stay out of the source tree's top level.
if [[ -z "$output" ]]; then
    mkdir -p dist
    output=dist/Flip-v90-dev.img
    if ((candidate)); then output=dist/Flip-v90-candidate.img; fi
fi
case "$output" in /*) ;; *) output="$PWD/$output" ;; esac
if [[ "$output" != *.img || -e "$output" || -L "$output" || ! -d "${output%/*}" ]]; then
    printf 'Output must be a new .img file in an existing directory: %s\n' "$output" >&2
    exit 2
fi

if ((bundle || candidate)); then
    for extra in "$output.xz" "$output.xz.sha256" "$output.binaries"; do
        [[ ! -e $extra && ! -L $extra ]] || { echo "Output exists: $extra" >&2; exit 2; }
    done
fi
kit=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/flip-build.XXXXXXXX")
cleanup() {
    if [ "$keep" = 1 ]; then
        printf 'Build workspace kept at %s\n' "$work" >&2
    else
        rm -rf -- "$work"
    fi
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
mkdir "$work/tools" "$work/staging"
if git -C "$kit" rev-parse --verify HEAD >/dev/null 2>&1 &&
    [[ -z $(git -C "$kit" status --porcelain --untracked-files=normal) ]]; then
    git -C "$kit" rev-parse HEAD > "$work/flip-revision.txt"
fi

# Every externally fetched input is checked before it is extracted or run.
fetch() {
    local url=$1 digest=$2 dest=$3
    printf 'Fetching %s\n' "${url##*/}"
    curl -fsSL --retry 2 --connect-timeout 20 --max-time 300 --output "$dest" -- "$url"
    printf '%s  %s\n' "$digest" "$dest" | sha256sum -c -
}

if ((bundle)); then
    if [[ -n ${FLIP_SOURCE_INPUTS:-} ]]; then
        (cd "$FLIP_SOURCE_INPUTS" && sha256sum -c CORE-INPUTS-SHA256SUMS)
        export FLIP_SOURCE_INPUTS=$(realpath "$FLIP_SOURCE_INPUTS")
    fi
    # Fetch the exact source for each locally rebuilt bundle core.
    while read -r key; do
        IFS=$'\t' read -r _ core_sha core_url _ < <(grep -m1 "^$key"$'\t' "$kit/licenses/beta2-sources.tsv")
        fetch "$core_url" "$core_sha" "$work/tools/$key.tar.gz"
    done < "$kit/scripts/source-built-cores.txt"
    while IFS=$'\t' read -r key name digest url; do
        if grep -qx "$key" "$kit/scripts/source-built-cores.txt"; then
            fetch "$url" "$digest" "$work/tools/$name"
        fi
    done < "$kit/scripts/source-built-extras.tsv"
    # Rebuild legacy C++ and assembly cores with the pinned ARMv5 musl GCC SDK.
    if grep -Eq '^(81|bluemsx|numero|mame2000|picodrive|prboom|snes9x2002|tyrquake)$' "$kit/scripts/source-built-cores.txt"; then
        sdk=armv5-eabi--musl--stable-2024.05-1.tar.xz
        fetch "https://toolchains.bootlin.com/downloads/releases/toolchains/armv5-eabi/tarballs/$sdk" \
            9825d9a4515a92d2251aab3228ddbb6258440b0f952b95fcaa94653a4b29c71a "$work/tools/$sdk"
    fi
    # Only the pinned gpSP core and existing notices come from the reference.
    fetch 'https://github.com/taichikuji/Flip/releases/download/v1.0.0/Flip-v90-v1.0.0.img.xz' \
        206f74e9362ab7d7087c2aa8c79b48bb2ca94f36e2e4ed6538d2a2e3a04620d1 "$work/tools/cores.img.xz"
fi

pool=https://deb.debian.org/debian/pool/main
tool() {
    fetch "$pool/$1" "$2" "$work/tool.deb"
    dpkg-deb -x "$work/tool.deb" "$work/tools"
}
# Apaczer/miyoo_st-sdl rev.2.1, built against the same SDL ABI as homebrew.
tool 'libs/libsdl1.2/libsdl1.2-dev_1.2.15+dfsg2-8_armel.deb' edc2aadd2b56c9809aee8fad31f8256d1519374406415cac1fb81c20e6799113
fetch 'https://codeload.github.com/Apaczer/miyoo_st-sdl/tar.gz/5e836681ea2bed99ceb0ec529f061161a1cbd83c' \
    8935e1358254dbbbec0197ace49ad6be8adafb6ff77d7d9f4b72c9b4b03274bb "$work/st.tar.gz"
mkdir "$work/tools/terminal"
tar -xzf "$work/st.tar.gz" --strip-components=1 -C "$work/tools/terminal"
tool 'f/fonts-dejavu/fonts-dejavu-core_2.37-6_all.deb' 8892669e51aab4dc56682c8e39d8ddb7d70fad83c369344e1e240bf3ca22bb76
tool 'z/zlib/zlib1g-dev_1.3.dfsg+really1.3.1-1+deb13u1_armel.deb' 7a3e39e2acce092c29cc8065a37050f9e7465e177e122f6020debe1455173e15
tool 'm/mtools/mtools_4.0.26-1_amd64.deb' 8a487e11fbd60daf9513cdc6c8035c5c67c62dc2b2d19af16b83ac6b134b8231
tool 'b/btrfs-progs/btrfs-progs_6.14-1_amd64.deb' ae3ab86d467b8b765ea1ea3e264c11a07a6f8a73e6b3df665c787d45b9b3491f
tool 'l/lzo2/liblzo2-2_2.10-2_amd64.deb' 4f08e092c76e425295a498cd547dc9b8f6a595473f3020ab8c96309b29872636
tool 's/squashfs-tools/squashfs-tools_4.6.1-1_amd64.deb' 0e185122f5858132bbc709e26228ba28cf7f0c41f6ed26e3f55f518f2a53b59d
tool 'l/lz4/liblz4-1_1.10.0-4_amd64.deb' c31ec4c7c82755a38b2f3fe066fc0c5518cc91a601a268fbcd19bdacb1f22e1e
fetch "$pool/b/busybox/busybox-static_1.37.0-6+b9_armel.deb" \
    f1fe993c6f6e36bef6e8bee505d04681661635c4c917e9d33b56984ebd9f9d31 "$work/busybox.deb"
fetch 'https://github.com/TriForceX/MiyooCFW/releases/download/2.0.0-beta-2/MiyooCFW.2.0.0-beta-2-67298a0.zip' \
    901aa22f7c672df97cf33c2ec58d594058c64c634b4c050edbc00919453891c7 "$work/miyoo.zip"

fetch 'https://ziglang.org/download/0.15.2/zig-x86_64-linux-0.15.2.tar.xz' \
    02aa270f183da276e5b5920b1dac44a63f1a49e55050ebde3aecc9eb82f93239 "$work/zig.tar.xz"
tar -xJf "$work/zig.tar.xz" -C "$work/tools"
fetch 'https://www.mpg123.de/download/mpg123-1.34.0.tar.bz2' \
    1973178986722c26d960ff706607fa409f657c06fba33b085cdf86e76a495e57 "$work/mpg123.tar.bz2"
fetch "$pool/a/alsa-lib/libasound2-dev_1.2.14-1+deb13u1_armel.deb" \
    e06f570fc381101f4d50888241be1e587153a708d33cc732a20329bcded99a0f "$work/alsa-dev.deb"

fetch 'https://codeload.github.com/MiyooCFW/kernel/tar.gz/437e6d57f136f50678c2327cc9d6200b44df9a28' \
    d61fbcd984079b600dadfd4d404dc9b7efd9362764e203ceb9b6fa36a887c67c "$work/miyoo-kernel.tar.gz"
fetch 'https://cdn.kernel.org/pub/tools/crosstool/files/bin/x86_64/14.2.0/x86_64-gcc-14.2.0-nolibc-arm-linux-gnueabi.tar.xz' \
    11db633415164c2b99b1616b67cdc2ebdbe7a57e19f88734e2104dc8449c2642 "$work/gcc.tar.xz"
bash "$kit/kernel/build.sh" "$work/miyoo-kernel.tar.gz" "$work/gcc.tar.xz" "$work/kernel"

# Private stock comparison image. Keep the allocator tied to its exact MBR.
case ${FLIP_PARITY:-0} in
    0) export FLIP_SYSTEM_MIB=128 ;;
    1) export FLIP_SYSTEM_MIB=320 ;;
    *) echo "FLIP_PARITY must be 0 or 1" >&2; exit 2 ;;
esac
export ZIG_GLOBAL_CACHE_DIR="$work/zig-cache" ZIG_LOCAL_CACHE_DIR="$work/zig-local"
"$work/tools/zig-x86_64-linux-0.15.2/zig" cc -target arm-linux-musleabi -mcpu=arm926ej_s \
    -Os -static -s -Wall -Wextra -Werror "$kit/src/menu.c" "$kit/src/settings.c" "$kit/src/sound.c" "$kit/src/keypad.c" "$kit/src/battery.c" "$kit/src/theme.c" "$kit/src/screen.c" -o "$work/flip-menu"

"$work/tools/zig-x86_64-linux-0.15.2/zig" cc -target arm-linux-musleabi -mcpu=arm926ej_s \
    -Os -static -s -Wall -Wextra -Werror -DFLIP_SYSTEM_MIB="$FLIP_SYSTEM_MIB" "$kit/src/storage.c" -o "$work/flip-storage"
"$work/tools/zig-x86_64-linux-0.15.2/zig" cc -target arm-linux-musleabi -mcpu=arm926ej_s \
    -Os -static -s -Wall -Wextra -Werror "$kit/src/launcher.c" "$kit/src/games.c" "$kit/src/apps.c" "$kit/src/app-profile.c" "$kit/src/keypad.c" "$kit/src/battery.c" "$kit/src/theme.c" "$kit/src/screen.c" -o "$work/flip-launcher"

export PATH="$work/tools/usr/bin:$work/tools/usr/sbin:$PATH"
export LD_LIBRARY_PATH="$work/tools/lib/x86_64-linux-gnu:$work/tools/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

python3 "$kit/scripts/build.py" "$work/miyoo.zip" "$work/busybox.deb" "$work/staging/Flip-v90.img" "$work/flip-menu" "$work/flip-storage" "$work/flip-launcher" \
    "$work/mpg123.tar.bz2" "$work/alsa-dev.deb" "$work/tools/zig-x86_64-linux-0.15.2/zig" "$work/kernel" "$work/tools"
# Copy into an exclusive regular file: don't overwrite an intervening file/link.
python3 - "$work/staging/Flip-v90.img" "$output" <<'PY'
from pathlib import Path
import sys
src, target = map(Path, sys.argv[1:])
with src.open("rb") as source, target.open("xb") as dest:
    zero = bytes(1024 * 1024)
    while chunk := source.read(len(zero)):
        if chunk == zero:
            dest.seek(len(chunk), 1)
        else:
            dest.write(chunk)
    dest.truncate(src.stat().st_size)
PY
sha256sum -- "$output"
if ((bundle || candidate)); then
    image_check=()
    if ((bundle)); then image_check=(--bundle "$work/tools/binaries"); fi
    python3 "$kit/tests/test_rootfs_image.py" "$output" "${image_check[@]}"
    xz -T2 -6 -k -- "$output"
    (set -C; cd -- "${output%/*}"; sha256sum -- "${output##*/}.xz" > "${output##*/}.xz.sha256")
    (set -C; cat "$work/tools/binaries" > "$output.binaries")
fi
