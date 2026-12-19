#!/usr/bin/env bash
# Build the MP3-only app against the ALSA library already in Flip's image.
set -euo pipefail
src=$1 headers=$2 zig=$3 root=$4 work=$5
kit=$(cd -- "$(dirname -- "$0")/.." && pwd)
printf '%s  %s\n' 1973178986722c26d960ff706607fa409f657c06fba33b085cdf86e76a495e57 "$src" \
    e06f570fc381101f4d50888241be1e587153a708d33cc732a20329bcded99a0f "$headers" | sha256sum -c
tar -xjf "$src" -C "$work"
dpkg-deb -x "$headers" "$work/alsa-dev"
mkdir "$work/mpg123-build"
cd "$work/mpg123-build"
export CC="$zig cc -target arm-linux-musleabi -mcpu=arm926ej_s"
export AR="$zig ar" RANLIB="$zig ranlib"
# mpg123 includes __FILE__ in errors. Keep random host paths out of SYSTEM.
../mpg123-1.34.0/configure --build=x86_64-pc-linux-gnu --host=arm-linux-musleabi \
    --with-cpu=generic_nofpu --with-audio=dummy --disable-shared --enable-static \
    --disable-network --disable-icy --disable-modules CFLAGS=-Os LDFLAGS=-static
make -j"${JOBS:-4}" src/libmpg123/libmpg123.la
"$zig" cc -target arm-linux-musleabi -mcpu=arm926ej_s -Os -dynamic -s -Wall -Wextra -Werror \
    -I"$work/alsa-dev/usr/include" -I"$work/mpg123-1.34.0/src/include" \
    "$kit"/src/{screen,theme,keypad,battery}.c "$kit"/src/music/{main,library,player,buttons,button-menu,title}.c \
    src/libmpg123/.libs/libmpg123.a "$root/usr/lib/libasound.so.2" -lm -o "$root/bin/flip-music"
mkdir -p "$root/usr/share/licenses/flip-music"
cp "$work/mpg123-1.34.0/"{COPYING,AUTHORS} "$root/usr/share/licenses/flip-music/"
