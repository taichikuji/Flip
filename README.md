# Flip

Flip is a music-first operating system in development for the original Powkiddy V90. The goal is to pick an album with the D-pad, turn the screen off, close the lid, and keep listening. Game support is in testing on the V90.

**Hardware verified:** Flip boots, renders, restarts and shuts down on the original V90. The Flip splash displays and the audio test is audible, though high software gain can buzz. Dev7's opt-in [USB serial console](docs/USB.md) works on a Mac via USB-A to USB-C; C-to-C did not enumerate on the tested device.

**Development:** In Apps, use L1/R1 to jump by initial and Up/Down to scroll help or output. In Music, use Left/Right to choose an album before pressing A. Copy files to the data partition with a card reader or **USB Tools → File Transfer** (MTP).

**Dev15:** FLIP stays on Home. Menus use compact headers and a single row of button hints; the music library shows five tracks at once. The source tree separates code, tests, and docs; builds write to dist/ by default.

**Dev14:** Software volume starts at 5/10 and is saved under Settings → Sound. Long song titles scroll, L2 toggles shuffle by default, and Start opens the launcher’s shutdown confirmation. The screen turns off when the data volume is unmounted and pending writes are saved.

**Dev13:** Rebuilds Linux 5.15.141 with user and group support for safe app launches. Home is Settings, Apps, Games; brightness lives under Settings → Display. The new image needs a full reflash so the kernel and modules stay matched.

**Dev12:** [Flip Music](docs/MUSIC.md) is the first bundled app. Copy local MP3s to DATA/Music, then choose Apps → Music. Browse folders as albums, pause/resume, seek, shuffle, and configure the shoulder buttons. This build retains the Linux 5.15.141-miyoo boot stack. Local MP3 playback and the software volume hotkey were confirmed on an original V90 running dev13. Closed-lid playback remains unverified.

Build it on Linux with `./build.sh`. The script provisions its own tools without sudo and cleans up by default. See [build and test instructions](docs/BUILD.md) and [upstream sources](docs/UPSTREAM.md).

## Getting started

The [local Beta 2 comparison build](docs/BETA2.md) adds a system picker and all 70 stock cores for testing. Keep the image private. Some stock cores contain [embedded ROM data](licenses/Beta2.md).

Home lists each console with games in `DATA/ROMs`, followed by **Apps** and **Settings**. Press **A** to browse a console or **X** to change its defaults. The standard build uses Gambatte for GB and GBC. Gearboy remains available for existing saves. Press the centre button and choose **Close Content** to return. [Test instructions, saves and hardware checks](docs/RETROARCH.md) · [Platform matrix](docs/CORE-MATRIX.md) · [1.0 release gates](docs/RELEASE-1.0.md)

**Apps** includes Music, [Explorer and Terminal](docs/GETTING-STARTED.md#4-explorer-and-editor).
Explorer edits small plain-text files on DATA. Turn File Transfer off before
using Explorer. macOS needs an [MTP client](docs/USB.md).

New to Flip? See the [first-boot and launcher guide](docs/GETTING-STARTED.md).
Copy a supported MiyooCFW musl `.ipk` or a `.sh` shortcut to `DATA/Apps` and open **Apps** on the
V90. **X** shows the instructions on the device. See the [Apps guide and
example](docs/LAUNCHER.md#apps) to set a title, description or icon.

## Repository layout

- [src/](src/) contains the launcher, system tools, and Flip Music.
- [rootfs/](rootfs/) is the filesystem overlay shipped on the V90.
- [scripts/](scripts/) assembles the image; [kernel/](kernel/) builds the V90 kernel.
- [tests/](tests/) contains the checks; [docs/](docs/) and [licenses/](licenses/) hold the guides and upstream notices.

Run `./build.sh` from the repository root. Images go to `dist/` unless you pass a path. See the [architecture map](docs/ARCHITECTURE.md) for what runs at boot.

Run a released disk image without a handheld using the [32 MiB ARM926 virtual V90](docs/V90-VM.md).

## First milestones

- [x] **Boot:** Flip’s own microSD image reached its Linux userspace marker on the original V90 display.
- [x] **Power controls:** dev2’s D-pad, Restart and Shut down worked on the original V90.
- [x] **Graphic menu:** dev3’s framebuffer screen, Restart and Shut down worked on the musl-based image.
- [x] **Debug:** USB serial console verified on a Mac with a USB-A-to-C data connection. USB is optional for boot.
- [x] **Audio:** the audio test is audible on the original V90, and local MP3 playback and software volume were confirmed on dev13.
- [x] **Player:** Flip Music played local MP3 files on the original V90 running dev13.
- [ ] **Playback follow-ups:** record physical results for album browsing, headphone output during MP3 playback, backlight-off and closed-lid playback, and battery life. Resume across sessions is separate; keep music and saved state separate from the system. Automatic lid detection is not assumed.

## What we learned from MiyooCFW

Both images in the [MiyooCFW 2.0.0 Beta 2 release](https://github.com/TriForceX/MiyooCFW/releases/tag/2.0.0-beta-2) were inspected offline. These are findings about that release, not evidence that Flip boots.

- **Boot chain:** the Allwinner boot ROM finds SPL/U-Boot at byte `8192` (`0x2000`), outside the partition table entries. The first partition is an 8 MiB FAT volume containing `boot.scr`, `zImage`, and the hardware descriptions (DTBs). U-Boot writes `uEnv.txt` at boot; it is not shipped in the FAT volume. The original boot script uses that environment and passes the second partition to Linux as its root filesystem. [Image layout](https://github.com/MiyooCFW/buildroot/blob/fc489c06805c6e818c30a2e19664a2a6246d7f3e/board/miyoo/genimage-sdcard.cfg) · [U-Boot config](https://github.com/MiyooCFW/uboot/blob/8b607b00bd13a828e61e9d14839037b36772ab0d/configs/miyoo_defconfig)
- **V90 hardware:** the release uses a patched Linux 5.15.141 kernel and an ARMv5TEJ, soft-float userspace. The V90 profile selects the ST7789S panel driver and keypad variant `5`; the Q90 uses keypad variant `6`. Preserve the kernel/module pairing and test the actual LCD and controls. [Board profiles](https://github.com/MiyooCFW/uboot/blob/8b607b00bd13a828e61e9d14839037b36772ab0d/drivers/video/sunxi/sunxi_display.c#L285-L305) · [Kernel source](https://github.com/MiyooCFW/kernel/tree/437e6d57f136f50678c2327cc9d6200b44df9a28)
- **USB serial:** the original serial script selects peripheral mode, stops MTP, and loads `g_serial`. BusyBox then provides a terminal on `ttyGS0`. Flip can do this from its own development init. Logs from before Linux starts USB are not available through that terminal. [Serial script](https://github.com/MiyooCFW/buildroot/blob/fc489c06805c6e818c30a2e19664a2a6246d7f3e/board/miyoo/main/apps/usb-serial-console/usb-serial.sh) · [Init configuration](https://github.com/MiyooCFW/buildroot/blob/fc489c06805c6e818c30a2e19664a2a6246d7f3e/board/miyoo/rootfs/etc/inittab)

## Development image

Start with the known bootloader placement, BOOT partition, and a matching kernel, DTB, and module set. Flip builds the Linux kernel and modules together and uses its own init scripts with a pinned BusyBox. The bootloader and DTB come from the verified MiyooCFW image. Use a separate test microSD and leave internal flash untouched.

[MiyooCFW's pinned release tree](https://github.com/TriForceX/MiyooCFW/tree/67298a0d2d6960aee62bfe66d753f9aff36bda3d) is the hardware reference, not the product. Keep upstream source revisions, licenses, and notices with any components we reuse.
