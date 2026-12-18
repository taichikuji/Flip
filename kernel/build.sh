#!/usr/bin/env bash
# Build the matching V90 kernel and modules and the host device tree compiler.
set -euo pipefail
archive=$(realpath "$1")
toolchain=$(realpath "$2")
kit=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
work=$(realpath -m "$3")
mkdir -p "$work/obj" "$work/toolchain"
tar -xf "$archive" -C "$work"
tar -xf "$toolchain" -C "$work/toolchain"
src="$work/kernel-437e6d57f136f50678c2327cc9d6200b44df9a28"
# Keep the dev15 panel initialization by default. Allow an isolated
# splash comparison on hardware without changing tty1 or the boot BMP.
if [[ ${FLIP_PANEL_SPLASH:-0} == 1 ]]; then
    patch -d "$src" -p1 < "$kit/kernel/flip-boot-splash.patch"
    python3 "$kit/scripts/splash.py" --kernel-header "$src/drivers/video/fbdev/flip-splash.h"
fi
patch -d "$src" -p1 < "$kit/kernel/flip-volume-steps.patch"
export ARCH=arm CROSS_COMPILE="$work/toolchain/gcc-14.2.0-nolibc/arm-linux-gnueabi/bin/arm-linux-gnueabi-"
export KBUILD_BUILD_TIMESTAMP='2025-11-30 00:00:00 UTC'
export KBUILD_BUILD_USER=flip KBUILD_BUILD_HOST=build KBUILD_BUILD_VERSION=1
make -C "$src" O="$work/obj" miyoo_defconfig
# The upstream single-user build cannot drop privileges from root.
"$src/scripts/config" --file "$work/obj/.config" --enable MULTIUSER --set-str LOCALVERSION '-miyoo-flip' \
    --enable SWAP --disable BTRFS_FS --enable SQUASHFS --enable SQUASHFS_LZ4 --disable SQUASHFS_ZLIB \
    --set-val LOG_BUF_SHIFT 14
make -C "$src" O="$work/obj" olddefconfig
grep -qx CONFIG_SWAP=y "$work/obj/.config"
make -C "$src" O="$work/obj" -j"${JOBS:-8}" zImage modules
make -C "$src" O="$work/obj" scripts_dtc
make -C "$src" O="$work/obj" INSTALL_MOD_PATH="$work/installed" INSTALL_MOD_STRIP=1 modules_install
# Build the small board clock module without copying hardware register code.
mkdir -p "$work/clock"
cp "$kit/kernel/flip-cpu-clock.c" "$kit/src/cpu-clock-rates.h" "$work/clock/"
printf '%s\n' 'obj-m := flip-cpu-clock.o' > "$work/clock/Makefile"
make -C "$src" O="$work/obj" M="$work/clock" modules
make -C "$src" O="$work/obj" M="$work/clock" INSTALL_MOD_PATH="$work/installed" INSTALL_MOD_STRIP=1 modules_install
rm -f -- "$work/installed/lib/modules/5.15.141-miyoo-flip/"{build,source}
