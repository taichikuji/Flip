#!/usr/bin/env bash
# Two cold boots, one private VFAT card. See docs/BUILD.md.
set -euo pipefail
umask 022
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
root=$work/root
mkdir -p "$root"/{bin,dev,etc,lib,usr/lib,usr/share,proc,sys,run,mnt}
cp -a "$1"/lib/{libc.so,libgcc_s.so.1,ld-musl-arm.so.1} "$root/lib/"
cp -L "$1"/usr/lib/{libasound.so.2,flip-miyoo/libz.so.1} "$root/lib/"
cp -a "$1/usr/lib/flip-miyoo" "$root/usr/lib/"
cp -a "$1/usr/share/fonts" "$root/usr/share/"
cp -a "$1"/mnt/{books,music} "$root/mnt/"
cp "$1/bin/busybox" "$root/bin/"
for cmd in sh mount mkdir mknod touch grep yes head time strings umount reboot sha256sum rm; do
    ln -s busybox "$root/bin/$cmd"
done
cp "$3" "$root/gmu.ipk"
cp "$4" "$root/reader.ipk"
chmod 644 "$root"/*.ipk
cc=(zig cc -target arm-linux-musleabi -mcpu=arm926ej_s -Os -s -I"$2")
"${cc[@]}" -dynamic src/{homebrew,app-profile,ipk}.c tests/homebrew/vm.c \
    "$root/lib/libz.so.1" -Dexecve=__wrap_execve -o "$root/test"
"${cc[@]}" -shared -fPIC -DIPK_VM tests/homebrew/input.c -o "$root/input.so"
cat >"$root/init" <<'INIT'
#!/bin/sh
set -e
export PATH=/bin
mount -t proc proc /proc
mount -t sysfs sys /sys
mount -t tmpfs tmpfs /run
mkdir -p /run/flip-data /dev/snd
for i in controlC0 pcmC0D0p timer; do
    test -e /dev/snd/$i || mknod /dev/snd/$i c 1 3
done
mount -t vfat -o noexec,nodev,nosuid,gid=1001,dmask=0002,fmask=0113 /dev/mmcblk0 /run/flip-data
touch /run/flip-data.mounted
cd /run/flip-data
if ! test -e resume; then
    mkdir Books Music
    yes 'A test line for the reader.' | head -300 >Books/Test.txt
    echo test >Music/Test.mp3
    touch GMU.persist Reader.persist
fi
grep MemTotal /proc/meminfo
touch /run/flip-usb.ffs
if /test 3</gmu.ipk </dev/tty1; then exit 1; fi
rm /run/flip-usb.ffs
for app in gmu reader; do
    time -v /test 3</$app.ipk </dev/tty1
    test ! -e /run/flip-usb.lock
done
strings .flip-gmu-v1 | grep '^Gmu.Volume='
strings .flip-reader-v1 | grep '^show_title_bar=false'
strings .flip-reader-v1 | grep '^address='
# Disabling must skip restore and commit, keeping the previous snapshot.
sha256sum .flip-gmu-v1 .flip-reader-v1 >/run/before
rm GMU.persist
touch disabled
/test 3</gmu.ipk </dev/tty1
sha256sum -c /run/before
rm disabled
touch GMU.persist resume
cd /
umount /run/flip-data
echo PASS
reboot -f
INIT
chmod 755 "$root/init" "$root/input.so"
mksquashfs "$root" "$work/fs" -comp lz4 -all-root -noappend -no-progress >/dev/null
truncate -s 64M "$work/data"
mkfs.vfat "$work/data"
for boot in first resume; do
    log=$work/$boot
    timeout 60 qemu-system-arm -M versatilepb -cpu arm926 -m 32M -display none -serial stdio \
        -monitor none -audio none -nic none -kernel "$5/zImage" -dtb "$5/versatile-pb.dtb" \
        -drive "if=sd,file=$work/data,format=raw" \
        -drive "if=none,file=$work/fs,format=raw,id=root,readonly=on" -device virtio-blk-pci,drive=root \
        -append 'console=ttyAMA0 root=/dev/vda ro rootfstype=squashfs init=/init panic=1' -no-reboot \
        | tr -d '\r' | tee "$log"
    grep -qx PASS "$log"
    grep -q 'DATA BUSY' "$log"
    grep -q 'Playlist length: 1 items' "$log"
done
grep -q 'Loading configuration /run/flip-app/.config/gmu/gmu.conf' "$work/resume"
test "$(grep '^Gmu.Volume=' "$work/first")" != "$(grep '^Gmu.Volume=' "$work/resume")"
first=$(grep '^address=' "$work/first")
second=$(grep '^address=' "$work/resume")
[[ ${second#address=} > ${first#address=} && ${first#address=} > 0000000000000000 ]]
echo 'PASS: GMU playlist and volume, Reader title setting and page across cold boots'
