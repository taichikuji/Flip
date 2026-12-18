#!/usr/bin/env bash
# Build the QEMU kernel only. Never flash this on a V90.
set -euo pipefail
[[ $# == 2 && ( $2 == squashfs || $2 == btrfs ) ]] || {
    echo "Usage: $0 NEW_OUTPUT {squashfs|btrfs}" >&2; exit 2;
}
here=$(cd -- "$(dirname -- "$0")" && pwd)
profile=$2
mkdir -- "$1"
out=$(cd -- "$1" && pwd)
mkdir "$out/linux" "$out/obj"
src="$out/linux"
obj="$out/obj"
rev=437e6d57f136f50678c2327cc9d6200b44df9a28
archive=${VM_KERNEL_ARCHIVE:-$out/miyoo-kernel.tar.gz}
if [[ -z ${VM_KERNEL_ARCHIVE:-} ]]; then
    curl -fsSL --retry 2 --max-time 300 "https://codeload.github.com/MiyooCFW/kernel/tar.gz/$rev" -o "$archive"
fi
printf '%s  %s\n' d61fbcd984079b600dadfd4d404dc9b7efd9362764e203ceb9b6fa36a887c67c "$archive" | sha256sum -c
tar -xf "$archive" --strip-components=1 -C "$src"
python3 "$here/configure-board.py" "$src"
export ARCH=arm CROSS_COMPILE=${CROSS_COMPILE:-arm-linux-gnueabi-}
command -v "${CROSS_COMPILE}gcc" >/dev/null || {
    echo "Install gcc-arm-linux-gnueabi or set CROSS_COMPILE to its prefix." >&2; exit 2;
}
export KBUILD_BUILD_TIMESTAMP='2025-11-30 00:00:00 UTC'
export KBUILD_BUILD_USER=flip KBUILD_BUILD_HOST=vm KBUILD_BUILD_VERSION=1
make -C "$src" O="$obj" miyoo_defconfig
case $profile in
    squashfs) fs=(--disable BTRFS_FS --enable SQUASHFS --enable SQUASHFS_LZ4 --disable SQUASHFS_ZLIB); check=SQUASHFS_LZ4;;
    btrfs) fs=(--enable BTRFS_FS --disable SQUASHFS); check=BTRFS_FS;;
esac
"$src/scripts/config" --file "$obj/.config" --enable MULTIUSER --enable SWAP --set-str LOCALVERSION '-flip-vm' \
    "${fs[@]}" --set-val LOG_BUF_SHIFT 14 \
    --disable KEYBOARD_MIYOO --disable BATTERY_MIYOO \
    --enable ARCH_VERSATILE --enable SERIAL_AMBA_PL011 --enable SERIAL_AMBA_PL011_CONSOLE \
    --enable MMC_ARMMMCI --enable FB_ARMCLCD --enable SERIO --enable SERIO_AMBAKMI \
    --enable INPUT_KEYBOARD --enable KEYBOARD_ATKBD \
    --enable PCI --enable PCI_VERSATILE --enable VIRTIO_MENU --enable VIRTIO_BLK --enable VIRTIO_PCI
make -C "$src" O="$obj" olddefconfig
for flag in ARCH_VERSATILE CPU_ARM926T SERIAL_AMBA_PL011_CONSOLE MMC_ARMMMCI FB_ARMCLCD \
            KEYBOARD_ATKBD SERIO_AMBAKMI VIRTIO_BLK VIRTIO_PCI PCI_VERSATILE VFAT_FS SWAP "$check"; do
    grep -qx "CONFIG_${flag}=y" "$obj/.config" || { echo "Missing CONFIG_$flag" >&2; exit 1; }
done
make -C "$src" O="$obj" -j"${JOBS:-8}" zImage versatile-pb.dtb
cp "$obj/arch/arm/boot/zImage" "$obj/arch/arm/boot/dts/versatile-pb.dtb" "$out/"
cp "$obj/.config" "$out/config"
printf '%s\n' "$profile" > "$out/filesystem"
