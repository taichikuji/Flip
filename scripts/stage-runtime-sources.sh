#!/usr/bin/env bash
# Stage sources for the bootloader, kernel, native tools and imported runtime.
# Run on the normal build host using a retained --keep-work bundle workspace.
set -euo pipefail
[[ $# == 2 ]] || { echo "Usage: $0 RETAINED-BUILD-WORK NEW-PRIVATE-OUTPUT" >&2; exit 2; }
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
work=$(realpath "$1")
out=$(realpath -m "$2")
[[ -f "$work/tools/binaries" && -f "$work/kernel/obj/.config" ]] || {
    echo 'Expected a completed bundle build retained with --keep-work' >&2; exit 2;
}
mkdir "$out"
mkdir "$out/debian" "$out/buildroot"

fetch() {
    curl -fsSL --retry 2 --connect-timeout 20 --max-time 900 -o "$2" -- "$1"
}
copy_pinned() {
    printf '%s  %s\n' "$2" "$work/$1" | sha256sum -c -
    cp "$work/$1" "$out/$1"
}
# These are the exact input archives and effective kernel configuration
# retained by build.sh, not a reconstruction from a version string.
copy_pinned miyoo-kernel.tar.gz d61fbcd984079b600dadfd4d404dc9b7efd9362764e203ceb9b6fa36a887c67c
copy_pinned mpg123.tar.bz2 1973178986722c26d960ff706607fa409f657c06fba33b085cdf86e76a495e57
copy_pinned st.tar.gz 8935e1358254dbbbec0197ace49ad6be8adafb6ff77d7d9f4b72c9b4b03274bb
cp "$work/kernel/obj/.config" "$out/kernel.config"
cp "$work/tools/binaries" "$out/binaries.sha256"
# Source for our original applications, patches and recipes from the exact checkout.
[[ -f "$work/flip-revision.txt" && -z $(git -C "$kit" status --porcelain --untracked-files=normal) &&
    $(git -C "$kit" rev-parse HEAD) == $(cat "$work/flip-revision.txt") ]] || {
    echo 'The retained build must come from this clean source revision' >&2; exit 1;
}
cp "$work/flip-revision.txt" "$out/flip-revision.txt"
git -C "$kit" archive --format=tar.gz HEAD > "$out/flip-source.tar.gz"

# U-Boot/SPL source: the actual Beta 2 release gitlink.
rev=8b607b00bd13a828e61e9d14839037b36772ab0d
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
git init -q "$scratch"
git -C "$scratch" fetch -q --depth=1 https://github.com/MiyooCFW/uboot.git "$rev"
[[ $(git -C "$scratch" rev-parse FETCH_HEAD) == "$rev" ]]
git -C "$scratch" archive --format=tar.gz "$rev" > "$out/uboot-source.tar.gz"
printf '%s\n' "$rev" > "$out/uboot-revision.txt"

# Use Buildroot's own source/notice and patch collection for the actual stock
# libraries. Restrict its targets to the imported runtime, not the stock games.
recipe=fc489c06805c6e818c30a2e19664a2a6246d7f3e
fetch "https://codeload.github.com/MiyooCFW/buildroot/tar.gz/$recipe" "$scratch/buildroot.tar.gz"
printf '%s  %s\n' 46c99dd7ed011d69de7d4789fcf5cd9d79d2584f80227013779439c1436c5580 "$scratch/buildroot.tar.gz" | sha256sum -c -
tar -xzf "$scratch/buildroot.tar.gz" --strip-components=1 -C "$out/buildroot" \
    --exclude='*/board/miyoo/main/roms'
make -C "$out/buildroot" O="$out/buildroot-output" miyoo_musl_defconfig
make -C "$out/buildroot" O="$out/buildroot-output" legal-info-prepare
packages=(alsa-lib alsa-utils bzip2 dosfstools freetype libjpeg libogg libpng libxml2 libzip libzlib mpg123 musl
          sdl sdl_gfx sdl_image sdl_ttf speex tiff tremor tslib umtprd webp xz retroarch host-gcc-final)
make -C "$out/buildroot" O="$out/buildroot-output" "${packages[@]/%/-all-legal-info}"

# Debian's .dsc contains source archive checksums for the exact versions
# used by the build. Retain the .dsc and all listed source archives.
debian_source() {
    local package=$1 path=$2 version=$3
    local target="$out/debian/$package" url="https://deb.debian.org/debian/pool/main/$path"
    mkdir "$target"
    local dsc="$package"_"$version.dsc"
    fetch "$url/$dsc" "$target/$dsc"
    awk '/^Checksums-Sha256:/{in_hashes=1; next} in_hashes && /^[[:space:]]/{print $1 "  " $3; next} in_hashes{exit}' \
        "$target/$dsc" > "$target/SHA256SUMS"
    [[ -s "$target/SHA256SUMS" ]]
    while read -r digest file; do
        [[ $digest =~ ^[0-9a-f]{64}$ && $file =~ ^[a-zA-Z0-9_.+~:-]+$ ]] || exit 1
        fetch "$url/$file" "$target/$file"
    done < "$target/SHA256SUMS"
    (cd "$target" && sha256sum -c SHA256SUMS)
}
debian_source busybox b/busybox 1.37.0-6
debian_source fonts-dejavu f/fonts-dejavu 2.37-6
debian_source libsdl1.2 libs/libsdl1.2 1.2.15+dfsg2-8
debian_source alsa-lib a/alsa-lib 1.2.14-1+deb13u1
debian_source zlib z/zlib 1.3.dfsg+really1.3.1-1+deb13u1
printf 'Runtime input staging completed; preserve the buildroot legal-info output, including warnings.\n'
