#!/usr/bin/env bash
# Use a private copy of a restored Flip root. Requires static qemu-arm.
set -euo pipefail
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
root=$work/root
cp -a "$1" "$root"
cp "$(command -v qemu-arm)" "$root/qemu-arm"
cc=(zig cc -target arm-linux-musleabi -mcpu=arm926ej_s -Os)
"${cc[@]}" -dynamic -I"$2" -Isrc tests/homebrew/target.c src/{ipk,apps,app-profile}.c \
    "$root/usr/lib/flip-miyoo/libz.so.1" -Dexecve=__wrap_execve -o "$root/test"
"${cc[@]}" -shared -fPIC tests/homebrew/input.c -o "$root/input.so"
mkdir -p "$root/run/flip-data/"{Apps,Music,Books}
echo "Test book" >"$root/run/flip-data/Books/Test.txt"

run_app() {
    mkdir "$root/run/flip-app"
    cp "$1" "$root/run/flip-data/Apps/Home Brew.IPK"
    truncate -s0 "$root/frame"
    timeout -k 2 24 unshare --map-user=1002 --map-group=1002 --keep-caps \
        chroot "$root" /qemu-arm -cpu arm926 -U LD_LIBRARY_PATH /test
}

# Pin only the test inputs. Neither archive is shipped on the image.
printf '%s  %s\n' \
    a632eb9ff3c465a46329983a035c20d196ac6a5309f9be03488947a045dcfd5a "$3" \
    e6129a9837b05a55d9f5aa4a1597617312244d8f8bc6ad02e25fc825df897ccb "$4" | sha256sum -c
for ipk in "$3" "$4"; do
    run_app "$ipk"
    test -s "$root/frame"
    echo "PASS: $ipk drew a 320x240 frame and exited on Menu"
    rm -rf "$root/run/flip-app"
done

mv "$root/usr/lib/flip-miyoo/libSDL-1.2.so.0" "$work/"
run_app "$4" >"$work/log" 2>&1 && exit 1
grep 'Error loading shared library libSDL-1.2.so.0' "$work/log"
