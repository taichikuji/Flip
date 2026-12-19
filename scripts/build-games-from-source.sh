#!/usr/bin/env bash
# Build test binaries only. Do not replace the proven binaries in the SD image.
set -euo pipefail

if [[ $# != 2 ]]; then
    echo "Usage: $0 EXTRACTED-SYSTEM NEW-OUTPUT-DIRECTORY" >&2
    exit 2
fi
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
system=$(realpath -- "$1")
out=$(realpath -m -- "$2")
[[ ! -e "$out" && ! -L "$out" && -d "${out%/*}" ]] || {
    echo "Output must be a new directory in an existing parent" >&2
    exit 2
}
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
inputs=$work/inputs
mkdir "$inputs"
export LC_ALL=C SOURCE_DATE_EPOCH=1703980800
export ZERO_AR_DATE=1
unset CFLAGS CPPFLAGS CXXFLAGS LDFLAGS CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH MAKEFLAGS MFLAGS
jobs=${JOBS:-$(nproc)}
debian=https://deb.debian.org/debian/pool/main
bootlin=https://toolchains.bootlin.com/downloads/releases/toolchains/armv5-eabi/tarballs
sdk=armv5-eabi--musl--stable-2024.05-1.tar.xz
recipe=fc489c06805c6e818c30a2e19664a2a6246d7f3e
ra=35e140ae0840b702a166ab5f1e35be32d065d6b5

fetch() {
    local name=$1 url=$2 sha=$3 base=${FLIP_GAMES_CACHE:-}
    local dest="$inputs/$1"
    if [[ -n "$base" && -f "$base/$name" ]]; then
        cp -- "$base/$name" "$dest"
    else
        curl -fsSL --retry 2 --connect-timeout 20 --max-time 300 --output "$dest" -- "$url"
    fi
    printf '%s  %s\n' "$sha" "$dest" | sha256sum -c -
}

# Retain the exact source revisions and Miyoo frontend patches from Beta 2.
fetch retroarch.tar.gz "https://codeload.github.com/libretro/RetroArch/tar.gz/$ra" \
    799a39a922cdf69cfafe0eeafd41cf834403e20618c0779418385030344fa1c2
IFS=$'\t' read -r _ gpsp_sha gpsp_url _ < <(grep -m1 $'^gpsp\t' "$kit/licenses/beta2-sources.tsv")
fetch gpsp.tar.gz "$gpsp_url" "$gpsp_sha"
fetch buildroot.tar.gz "https://codeload.github.com/MiyooCFW/buildroot/tar.gz/$recipe" \
    46c99dd7ed011d69de7d4789fcf5cd9d79d2584f80227013779439c1436c5580
fetch "$sdk" "$bootlin/$sdk" 9825d9a4515a92d2251aab3228ddbb6258440b0f952b95fcaa94653a4b29c71a
fetch sdl.deb "$debian/libs/libsdl1.2/libsdl1.2-dev_1.2.15+dfsg2-8_armel.deb" \
    edc2aadd2b56c9809aee8fad31f8256d1519374406415cac1fb81c20e6799113
fetch alsa.deb "$debian/a/alsa-lib/libasound2-dev_1.2.14-1+deb13u1_armel.deb" \
    e06f570fc381101f4d50888241be1e587153a708d33cc732a20329bcded99a0f

mkdir -p "$work/"{sdk,recipes,retroarch,gpsp,result} "$work/staging/usr/"{bin,lib}
tar -xJf "$inputs/$sdk" --strip-components=1 -C "$work/sdk"
(cd "$work/sdk" && ./relocate-sdk.sh)
cross=$work/sdk/bin/arm-buildroot-linux-musleabi-
tar -xzf "$inputs/buildroot.tar.gz" --strip-components=1 -C "$work/recipes" \
    --wildcards '*/package/retroarch/*.patch' '*/package/libretro-gpsp/*.patch'
tar -xzf "$inputs/retroarch.tar.gz" --strip-components=1 -C "$work/retroarch"
for p in "$work/recipes/package/retroarch/"*.patch; do
    patch --batch --fuzz=0 -p1 -d "$work/retroarch" < "$p"
done

# Link against the SDL, ALSA and zlib shipped on the target, not host packages.
dpkg-deb -x "$inputs/sdl.deb" "$work/staging"
dpkg-deb -x "$inputs/alsa.deb" "$work/staging"
stage=$work/staging
sdl=$system/usr/lib/flip-miyoo/libSDL-1.2.so.0
zlib=$system/usr/lib/flip-miyoo/libz.so.1
alsa=$system/usr/lib/libasound.so.2
ts=$system/usr/lib/flip-miyoo/libts.so.0
for so in "$sdl" "$zlib" "$alsa" "$ts"; do
    if [[ ! -f "$so" ]]; then
        printf 'Missing %s (use an extracted Flip SYSTEM)\n' "$so" >&2
        exit 1
    fi
done
ln -s "$sdl" "$stage/usr/lib/libSDL.so"
ln -s "$zlib" "$stage/usr/lib/libz.so"
ln -s "$alsa" "$stage/usr/lib/libasound.so"
cat > "$stage/usr/bin/sdl-config" <<EOF
#!/bin/sh
case \$1 in
    --cflags) printf '%s\\n' '-I$stage/usr/include/SDL -I$stage/usr/include/arm-linux-gnueabi' ;;
    --libs) printf '%s\\n' '-lSDL' ;;
    *) exit 2 ;;
esac
EOF
chmod +x "$stage/usr/bin/sdl-config"
link="-Wl,-rpath-link,$system/usr/lib/flip-miyoo:$system/usr/lib:$system/lib"
make -C "$work/retroarch" -f Makefile.miyoo -j"$jobs" STAGING_DIR="$stage" \
    CC="${cross}gcc -ffile-prefix-map=$work=/build/flip-games" \
    CXX="${cross}g++ -no-pie -ffile-prefix-map=$work=/build/flip-games $link" \
    GCW0_FREETYPE_CONFIG=/bin/true
"${cross}strip" --strip-unneeded "$work/retroarch/retroarch"
install -m 0755 "$work/retroarch/retroarch" "$work/result/retroarch"

# Same SDK, clean source path and flags for both. PGO is off for both rather
# than applying GCC 9's Beta 2 profile data with a different GCC version.
flags="-Ofast -fdata-sections -ffunction-sections -fsingle-precision-constant -flto -marm -mfloat-abi=soft"
for mib in 32 4; do
    tar -xzf "$inputs/gpsp.tar.gz" --strip-components=1 -C "$work/gpsp"
    for p in "$work/recipes/package/libretro-gpsp/"*.patch; do
        patch --batch --fuzz=0 -p1 -d "$work/gpsp" < "$p"
    done
    # Keep the mmap-based Miyoo dynarec, but use position-independent code
    # with this newer SDK and avoid an executable stack from the assembly stub.
    CFLAGS="$flags -ffile-prefix-map=$work=/build/flip-games -DROM_BUFFER_SIZE=$mib" \
        make -C "$work/gpsp" -j"$jobs" LDFLAGS="-Wl,-z,noexecstack" \
        platform=miyoo PROFILE=0 CC="${cross}gcc" CXX="${cross}g++" AR="${cross}ar" \
        fpic="-fPIC -DPIC" OPTIMIZE=-Wl,--gc-sections
    "${cross}strip" --strip-unneeded "$work/gpsp/gpsp_libretro.so"
    install -m 0644 "$work/gpsp/gpsp_libretro.so" "$work/result/gpsp-${mib}MiB_libretro.so"
    cp "$work/gpsp/COPYING" "$work/result/gpSP-COPYING.txt"
    rm -rf -- "$work/gpsp"
    mkdir "$work/gpsp"
done

{
    printf 'MiyooCFW recipe: %s\nRetroArch: %s\ngpSP: %s\nSDK: %s\n' "$recipe" "$ra" "${gpsp_url##*/}" "$sdk"
    "${cross}gcc" --version | sed -n '1p'
    printf 'gpSP flags: %s; platform=miyoo; PIC; PROFILE=0; ROM_BUFFER_SIZE=32 or 4\n' "$flags"
    printf 'Linked SYSTEM dependencies (SHA-256):\n'
    for so in "$sdl" "$alsa" "$zlib" "$ts"; do
        printf '%s  %s\n' "$(sha256sum < "$so" | cut -d' ' -f1)" "${so##*/}"
    done
} > "$work/result/BUILD-INFO.txt"
(cd "$work/result" && sha256sum retroarch *_libretro.so > SHA256SUMS)
mkdir "$out"
cp -- "$work/result/"* "$out/"
