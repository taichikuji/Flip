# Flip

Flip is a music-first operating system in development for the original Powkiddy V90. The goal is to pick an album with the D-pad, turn the screen off, close the lid, and keep listening. Music comes first; games and Q90 support can follow.

**Status:** boot, graphics, navigation, restart and shutdown confirmed on a physical original V90 through dev3, using the official MiyooCFW Beta 2 musl boot components. Dev5’s Flip splash was confirmed on hardware, but its full-scale tone remained quiet. Dev6 adds [an adjustable software volume](AUDIO.md) to Test Audio using the Miyoo mixer. Its effect on physical output is not yet verified.

Dev7 adds opt-in [USB modes and diagnostics](USB.md), plus a read-only battery voltage display. Actual Mac connectivity still needs a hardware test.

Dev8 allocates a separate [FLIPDATA volume](STORAGE.md) on first boot for Music and ROMs.

Build it on Linux with `./build.sh`. The script provisions its own tools without sudo and cleans up by default. See [build and test instructions](BUILD.md) and [upstream sources](UPSTREAM.md).

For a map of the code, boot path, and launcher boundary, see [ARCHITECTURE.md](ARCHITECTURE.md).

## First milestones

- [x] **Boot:** Flip’s own microSD image reached its Linux userspace marker on the original V90 display.
- [x] **Power controls:** dev2’s D-pad, Restart and Shut down worked on the original V90.
- [x] **Graphic menu:** dev3’s framebuffer screen, Restart and Shut down worked on the musl-based image.
- [ ] **Debug:** bring up a USB serial console in the development image. Check whether a connected Mac sees it independently of the screen test. USB is optional for boot; keep the microSD workflow usable without it.
- [ ] **Audio:** play a WAV through the headphone jack, then try local MP3 playback with the backlight off. Check whether listening works with the lid closed, and measure battery life on hardware.
- [ ] **Player:** add album browsing and playback resume. Keep music and saved state separate from the system. Automatic lid detection is not assumed.

## What we learned from MiyooCFW

Both images in the [MiyooCFW 2.0.0 Beta 2 release](https://github.com/TriForceX/MiyooCFW/releases/tag/2.0.0-beta-2) were inspected offline. These are findings about that release, not evidence that Flip boots.

- **Boot chain:** the Allwinner boot ROM finds SPL/U-Boot at byte `8192` (`0x2000`), outside the partition table entries. The first partition is an 8 MiB FAT volume containing `boot.scr`, `zImage`, and the hardware descriptions (DTBs). U-Boot writes `uEnv.txt` at boot; it is not shipped in the FAT volume. The original boot script uses that environment and passes the second partition to Linux as its root filesystem. [Image layout](https://github.com/MiyooCFW/buildroot/blob/fc489c06805c6e818c30a2e19664a2a6246d7f3e/board/miyoo/genimage-sdcard.cfg) · [U-Boot config](https://github.com/MiyooCFW/uboot/blob/8b607b00bd13a828e61e9d14839037b36772ab0d/configs/miyoo_defconfig)
- **V90 hardware:** the release uses a patched Linux 5.15.141 kernel and an ARMv5TEJ, soft-float userspace. The V90 profile selects the ST7789S panel driver and keypad variant `5`; the Q90 uses keypad variant `6`. Preserve the kernel/module pairing and test the actual LCD and controls. [Board profiles](https://github.com/MiyooCFW/uboot/blob/8b607b00bd13a828e61e9d14839037b36772ab0d/drivers/video/sunxi/sunxi_display.c#L285-L305) · [Kernel source](https://github.com/MiyooCFW/kernel/tree/437e6d57f136f50678c2327cc9d6200b44df9a28)
- **USB serial:** the original serial script selects peripheral mode, stops MTP, and loads `g_serial`. BusyBox then provides a terminal on `ttyGS0`. Flip can do this from its own development init. Logs from before Linux starts USB are not available through that terminal. [Serial script](https://github.com/MiyooCFW/buildroot/blob/fc489c06805c6e818c30a2e19664a2a6246d7f3e/board/miyoo/main/apps/usb-serial-console/usb-serial.sh) · [Init configuration](https://github.com/MiyooCFW/buildroot/blob/fc489c06805c6e818c30a2e19664a2a6246d7f3e/board/miyoo/rootfs/etc/inittab)

## Development image

Start with the known bootloader placement, BOOT partition, and a matching kernel, DTB, and module set. The dev0 assembler builds a small root filesystem with Flip's own init and a pinned BusyBox. It reuses the known boot components; building those components from source remains future work. Keep the first hardware test narrowly scoped: boot, display, input, and optional USB serial. Leave out GMenu2X, RetroArch, the first-run wizard, and swap unless measurements give us a reason to add it. Use a separate test microSD and leave internal flash untouched.

[MiyooCFW's pinned release tree](https://github.com/TriForceX/MiyooCFW/tree/67298a0d2d6960aee62bfe66d753f9aff36bda3d) is the hardware reference, not the product. Keep upstream source revisions, licenses, and notices with any components we reuse.
