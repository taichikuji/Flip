# Flip boot diagnostics

## First-boot checkpoints

Read the current boot log in RAM at `/run/flip-boot.log` and use `dmesg` for
kernel messages. Panel, swap, storage or USB errors can save a snapshot to
`FLIPBOOT.TXT` and `FLIPDMESG.TXT` on **BOOT** (older cards use **FLIPBOOT**).
A successful boot leaves these files alone, so they may describe an older boot.
A hang before error handling or an unwritable BOOT can leave no report.
Setup failures that reach the retry screen also save `FLIPFAIL.TXT` and
`FLIPFAIL-DMESG.TXT`. The welcome marker remains persistent.

| Last DATA checkpoint (log prefix `FLIPDATA:`) | What completed |
| --- | --- |
| `probe start` | Checked the root device. The initial storage probe is next. |
| `probe new` | Found a fresh card. Flip checks the welcome marker. |
| `welcome enter` | About to start flip-menu on tty1. |
| `welcome frame 1 written` | The first framebuffer write returned. The menu now waits for input. This cannot confirm LCD scanout. |
| `welcome exit=0` | The final A press was accepted. A nonzero exit stops setup before partitioning. |
| `preparing data volume` | Preparation is about to begin. Keep power on. |
| `probe ready` | Existing DATA volume detected. Expect no welcome or formatting. |

On a spare freshly flashed card, check that all four pages are visible
and require a fresh A press. Do not advance blindly. After confirmation,
wait for **Safe to switch off now** before switching off. Boot again and
check that Home appears and files survive. A log entry alone is never a
safe removal signal.

## V90 display comparison

Dev15 (`ba71158`) worked on the original V90. Dev16 changed both tty1
timing and the panel module. In the pinned kernel, [entering graphics
mode](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/drivers/tty/vt/vt_ioctl.c#L252-L278)
blanks the VT and [fbcon initialization](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/drivers/video/fbdev/core/fbcon.c#L1116-L1137)
gates its initial mode setup on KD_TEXT. The splash patch also changes
the initial VRAM contents. The device logs do not distinguish these effects.

The default restores dev15 panel initialization and delays KD_GRAPHICS
until the UI maps fb0. A brief transition after the U-Boot logo is expected.
To isolate the changes on separate fresh cards, keep the same source revision
and use clean builds for each comparison.

| tty1 during modprobe | Stock driver | Patched driver |
| --- | --- | --- |
| Text (default) | Control | Splash only |
| Early graphics | tty1 only | Both dev16 changes |

For the patched column set `FLIP_PANEL_SPLASH=1` when running `./build.sh`.
For the early row only, use a disposable checkout and restore just
`rootfs/etc/flip-init` from `a01b9d2`. Keep the new flip-data and flip-menu
diagnostics in all four cases. Software tests cannot identify which
combination produces visible frames on the physical LCD.

## Historical dev1 notes


On the first original Powkiddy V90 hardware test, dev0 reached U-Boot's
`Starting kernel…` but showed no Flip text or USB serial port after a minute.
This does not say whether Linux stalled or Linux ran without visible output.

Dev1 keeps the same SPL, U-Boot, kernel, device tree and partition layout.
It no longer imports the generated uEnv.txt: the file captured on the V90
contained unexpected binary bytes intermixed with the expected settings. The
board arguments come from U-Boot’s in-memory environment. The build also
tries to write a startup checkpoint and kernel log to the FAT boot volume
before bringing up the screen, then updates them after the display and USB steps.
Whether the bad environment file caused the stall is unconfirmed. The Linux root remains read-only.

1. With the console off, flash the extracted `Flip-v90-dev1.img` to the same
   spare microSD using the [Etcher steps](BUILD.md#flash-with-balenaetcher). Use
   the dev1 image in place of dev0. Flashing erases the card.
2. Start the V90 and note the last thing on-screen after one minute. Check the
   Mac for a new serial port if convenient. If you have the USB shell, run
   `poweroff` there and wait for Linux to halt. Otherwise, switch OFF once the
   test has settled. Use the physical OFF switch before removing the card.
3. On the Mac, open the FAT volume named `BOOT` (or `FLIPBOOT` on older cards) and look for these files:

   - `FLIPBOOT.TXT`: last startup checkpoint. If present, Linux mounted the
     root filesystem and ran Flip's startup code.
   - `FLIPDMESG.TXT`: Linux messages as of that checkpoint.
   - `uEnv.txt`: U-Boot's generated board settings, independent of Linux.

   Missing Flip logs mean only that no checkpoint was written; this can also
   happen if Linux could not mount or write the FAT volume.

Run `./build.sh` to build `Flip-v90-dev1.img` on Debian as in the
[build guide](BUILD.md#one-command-build). The diagnostic USB shell has root
access without a password; connect only to a trusted machine.
