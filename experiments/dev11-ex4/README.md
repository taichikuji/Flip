# Flip dev11-ex4: V90 keypad and LCD pin declarations

Dev11-ex3 reached userspace on a physical V90 and mounted Btrfs, registered its
framebuffer, and opened its ALSA mixer. It did not open Welcome: the polled
keypad failed with `PE2 already requested by keypad`, `failed to get gpio` and
`error -22`. The Suniv pin-controller enforces strict pin ownership. The
keypad had both a `gpio_in` pinctrl group and GPIO descriptors for the same
pins. Ex4 removes the first declaration and puts the pull-up bias on each GPIO
descriptor. This retains all 15 active-low keys and their codes.

The same hardware log flagged unknown PD22 and PD23 in the LCD group. They
are not declared by the F1C100s pin controller, so the LCD group now uses the
remaining supported pins. A framebuffer registered in the kernel does not
prove the panel is visibly working. Visible Welcome and the physical buttons
must still be checked on the V90.

The **only** changed file in the flashed image is `FLIPBOOT/flip-v90.dtb`.
The kernel binary, boot script, launcher, modules, and all bytes outside
FLIPBOOT remain unchanged. The machine model in the kernel log identifies
dev11-ex4; the reused userspace logger may still say dev11-ex3.

## Test

- On the spare **dev11-ex3** SD card only, you can back up its existing
  `FLIPBOOT/flip-v90.dtb` to your computer and replace it with the ex4
  board file. Eject before putting it back into the V90. Do not copy it onto
  stable dev11 or dev11-ex2. This does not reflash or format the card.
- Alternatively, unzip and flash the full ex4 image to a spare or backed-up
  card. Flashing erases the selected card.
- Look for **Welcome** and test **A** only once it is visible. If still blank,
  do not press buttons blindly: give it time to settle, then collect
  `FLIPBOOT.TXT` and `FLIPDMESG.TXT` from FLIPBOOT. The serial fault beacon
  only appears when Flip detects a missing framebuffer or keypad.

## Recreate the release

Build the updated board DTB using the [Linux 6.18 build](../dev11-ex3/README.md)
with `KEEP_WORK=1`. Its path under the printed build directory is
`obj/arch/arm/boot/dts/allwinner/suniv-f1c100s-flip-v90.dtb`. Obtain the
[published dev11-ex3 ZIP](https://github.com/taichikuji/Flip/releases/tag/v0.0.1-dev.11-ex3)
and run:

```sh
python3 experiments/dev11-ex4/package.py Flip-v90-dev11-ex3.zip /path/to/suniv-f1c100s-flip-v90.dtb out-ex4
```

The packaging script verifies the ex3 input checksum, DTB readback, and
byte-for-byte preservation of the bootloader, partition table, and root.
It writes only to an image file; it never opens a physical device.
