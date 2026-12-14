#!/usr/bin/env bash
# Build the kernel, preserve the stable disk geometry, and package a test image.
set -euo pipefail
kit=$(cd -- "$(dirname -- "$0")" && pwd)
out=$(realpath -m -- "${1:-out}")
work=$(mktemp -d)
trap 'if [[ ${KEEP_WORK:-0} == 1 ]]; then printf "Build directory: %s\n" "$work"; else rm -rf -- "$work"; fi' EXIT
version=6.18.68
fetch() {
    local url=$1 sha=$2 file=$3 local_file=${4:-}
    if [[ -n $local_file ]]; then cp -- "$local_file" "$file"
    else curl --fail --location --silent --show-error --retry 2 "$url" -o "$file"
    fi
    printf '%s  %s\n' "$sha" "$file" | sha256sum -c
}
fetch "https://cdn.kernel.org/pub/linux/kernel/v6.x/linux-$version.tar.xz" \
    9d7f704852de64d324b3583de3c639762895dfb4a00ef788a7109ac6591e340b \
    "$work/kernel.tar.xz" "${KERNEL_ARCHIVE:-}"
fetch https://github.com/taichikuji/Flip/releases/download/v0.0.1-dev.11/Flip-v90-dev11.zip \
    b18d3d3c5eabf1bda827a7732f6bf6aecef61e9c4224ccdbd861832a177c0cda \
    "$work/base.zip" "${BASE_ZIP:-}"

tar -xf "$work/kernel.tar.xz" -C "$work"
src="$work/linux-$version"
obj="$work/obj"
driver="$src/drivers/video/fbdev/flip-v90"
mkdir -p "$driver" "$obj"
cp "$kit/"{Kconfig,display.c,battery.c,registers.h} "$driver/"
printf '%s\n' 'obj-$(CONFIG_FLIP_V90) += display.o battery.o' > "$driver/Makefile"
printf '\nsource "drivers/video/fbdev/flip-v90/Kconfig"\n' >> "$src/drivers/video/fbdev/Kconfig"
printf '\nobj-$(CONFIG_FLIP_V90) += flip-v90/\n' >> "$src/drivers/video/fbdev/Makefile"
cp "$kit/suniv-f1c100s-flip-v90.dts" "$src/arch/arm/boot/dts/allwinner/"
cp "$kit/flip_defconfig" "$obj/.config"

export ARCH=arm CROSS_COMPILE="${CROSS_COMPILE:-arm-linux-gnueabi-}"
export KBUILD_BUILD_TIMESTAMP='2025-11-30 00:00:00 UTC'
export KBUILD_BUILD_USER=flip KBUILD_BUILD_HOST=build KBUILD_BUILD_VERSION=1
make -C "$src" O="$obj" olddefconfig
for option in AEABI MACH_SUNIV BTRFS_FS FB_DEVICE FRAMEBUFFER_CONSOLE FLIP_V90 \
    BACKLIGHT_PWM KEYBOARD_GPIO_POLLED SND_SUN4I_CODEC DMA_SUN4I DEVTMPFS_MOUNT; do
    grep -qx "CONFIG_$option=y" "$obj/.config" || { echo "Missing CONFIG_$option" >&2; exit 1; }
done
for option in USB_FUNCTIONFS USB_G_SERIAL; do
    grep -qx "CONFIG_$option=m" "$obj/.config" || { echo "Missing module CONFIG_$option" >&2; exit 1; }
done
make -C "$src" O="$obj" -j"${JOBS:-$(nproc)}" zImage allwinner/suniv-f1c100s-flip-v90.dtb modules
make -C "$src" O="$obj" INSTALL_MOD_PATH="$work/installed" INSTALL_MOD_STRIP=1 \
    DEPMOD="${DEPMOD:-depmod}" modules_install
# The source/build symlink is host-only and cannot be resolved on the V90.
find "$work/installed/lib/modules" -maxdepth 2 -name build -type l -delete
"${ZIG:-zig}" cc -target arm-linux-musleabi -mcpu=arm926ej_s -Os -static -s \
    -Wall -Wextra -Werror "$kit/audio-init.c" -o "$work/flip-audio-init"
python3 "$kit/package.py" "$work/base.zip" "$obj/arch/arm/boot/zImage" \
    "$obj/arch/arm/boot/dts/allwinner/suniv-f1c100s-flip-v90.dtb" \
    "$work/installed/lib/modules" "$work/flip-audio-init" "$out"
