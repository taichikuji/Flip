# Flip dev11-ex3: full-system Linux 6.18 experiment

This image attempts to boot the normal Flip dev11 launcher, settings and storage
on Linux 6.18.68 for the **original Powkiddy V90**. It is not dev12 or an update
in place. Keep your stable card untouched. Graphics, controls, sound, startup,
restart and shutdown need a real V90 test before promoting this release.

## What changed

| Component | dev11-ex3 |
| --- | --- |
| Boot | Same SPL/U-Boot and partition geometry as dev11. ARMv5 EABI, the successful setting from dev11-ex2. |
| Flip | Existing launcher, themes, welcome and FLIPDATA allocator. Boot the normal read-only Btrfs root instead of the ex2 RAM-based probe. |
| Screen | V90 ST7789S parallel CPU interface and RGB565 framebuffer on TCON0 + DEBE. Keeps the command sequence and timing from [MiyooCFW](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/drivers/video/fbdev/st7789sfb.c), with bounded waits, kernel-managed clocks/resets/DMA and GPIO descriptors. Uses the TCON interrupt for frame updates; no SPI driver or Miyoo framebuffer private ioctl. |
| Controls and brightness | Native polled GPIO keys using [V90 profile 5, layout 1](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/drivers/input/keyboard/miyoo_kbd.c). Native PWM1 on PE6 for the existing 0–10 brightness levels. |
| Battery | LRADC with dev11's millivolt conversion, no invented charge flag. No low-battery shutdown change. |
| Sound | Native F1C100s ALSA codec + DMA and PA0 speaker enable. Conservative startup gain; confirm actual sound and volume on hardware. No assumption about jack detection. |
| USB | Gadget modules built for 6.18. USB is off on normal boot until enabled in Settings. If the framebuffer or keypad is missing the system skips first-run storage setup and emits a read-only USB boot message, not a root shell. |
| Power | Mainline watchdog restart and the existing BusyBox shutdown flow. The physical rocker still cuts power. |

No 5.15.141 kernel modules are carried into the new root filesystem. The Flip
userspace and U-Boot are deliberately not redesigned as part of this test.
The separate dev11 first-boot storage workaround is **not** bundled here.

## Test on a spare card

1. Extract the ZIP and use balenaEtcher to flash the IMG to a **spare microSD**.
   Flashing erases the selected card. Keep the stable dev11 card unchanged.
2. First goal: the welcome appears and A advances. Keep the console powered
   during setup (one restart expected). Check Home navigation, theme persistence
   and the center button's screen toggle.
3. Test Restart, then Shut Down. Wait before switching the physical rocker off.
   Check FLIPDATA on the Mac; ignore any prompt to initialize a Linux partition.
4. If the screen stays on the splash or goes black, try the known USB-A to
   USB-C data cable and inspect the serial port at 115200 baud. If the system
   detected a missing framebuffer or keypad it prints the status every
   three seconds. If it stays blank and you never started the welcome/storage
   setup, wait a minute, switch off, and check FLIPBOOT/FLIPBOOT.TXT and
   FLIPBOOT/FLIPDMESG.TXT. Do not retry by flashing the stable card.

## Reproducible build

On Debian x86-64 install standard build tools: `build-essential bash curl xz-utils
flex bison m4 bc python3 mtools btrfs-progs kmod`. Have an ARM EABI cross compiler
(`gcc-arm-linux-gnueabi` or the [GCC 14.2 toolchain](https://cdn.kernel.org/pub/tools/crosstool/files/bin/x86_64/14.2.0/))
and Zig 0.15.2 on PATH. The inputs are SHA-256 pinned:

```sh
bash experiments/dev11-ex3/build.sh out-dev11-ex3
```

Set `CROSS_COMPILE`, `ZIG`, or `DEPMOD` to override tool paths. Set
`KERNEL_ARCHIVE` or `BASE_ZIP` to use already downloaded inputs. Set
`KEEP_WORK=1` to retain the kernel build directory. The script compiles the new
kernel, board DT and modules, restores the verified dev11 files into a working
copy, replaces the kernel-dependent files, checks the rebuilt Btrfs volume and
verifies the files written to the boot partition. No physical device is opened.

The display register header definitions derive from the same pinned MiyooCFW
tree; their original license notices are retained. The Linux source is
[6.18.68](https://cdn.kernel.org/pub/linux/kernel/v6.x/linux-6.18.68.tar.xz).
