#!/usr/bin/env bash
# Host only. Pass a built VICE core and the directory containing libretro.h.
set -eu
dir=$(mktemp -d)
trap 'rm -rf -- "$dir"' EXIT
gcc -O2 -I"$2" "$(dirname "$0")/probe.c" -L"$(dirname "$1")" -Wl,-rpath,"$(dirname "$1")" -l:vice_x64_libretro.so -o "$dir/test"
cd "$dir"
# BASIC SYS 2061 followed by INC $D020 / JMP $080D.
printf '\x01\x08\x0b\x08\x0a\x00\x9e2061\x00\x00\x00\xee\x20\xd0\x4c\x0d\x08' >probe.prg
timeout 30 ./test "$dir/probe.prg"
