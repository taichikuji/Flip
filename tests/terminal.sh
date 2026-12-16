#!/usr/bin/env bash
# Real Linux PTY, SDL dummy video. Run the image shell via a second qemu-user.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
zig cc -target arm-linux-musleabi -mcpu=arm926ej_s -Os -shared -fPIC \
    -I"$2" tests/terminal_keys.c -o "$work/keys.so"
export TEST_BUSYBOX="$(realpath "$1/bin/busybox")"
printf '%s\n' '#!/bin/sh' 'exec qemu-arm -cpu arm926 "$TEST_BUSYBOX" sh "$@"' >"$work/shell"
chmod +x "$work/shell"
timeout -k 1 10 unshare --map-user=1002 --map-group=1002 \
    qemu-arm -cpu arm926 -L "$1" -E LD_LIBRARY_PATH=/usr/lib/flip-miyoo \
    -E SDL_VIDEODRIVER=dummy -E SHELL="$work/shell" -E LD_PRELOAD="$work/keys.so" \
    -E HOME="$work" "$1/bin/st-sdl" -o "$work/out" 2>"$work/err"
grep -q 'BusyBox' "$work/out"
if grep 'unknown csi' "$work/err"; then exit 1; fi
grep -q 'uid=1002.*gid=1002' "$work/out"
echo 'PASS: st-sdl typed id over a PTY and exited with the center key'
