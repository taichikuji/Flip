# Flip dev11-ex5: ST7789S RGB565 initialization

With the ex4 board description, Iván confirmed that Welcome and Home run and
the controls respond on the original V90. The LCD shows a repeated image with
incorrect colors. The driver configured its framebuffer and the display engine
for RGB565, but did not configure the panel's input format after hardware reset.
The [ST7789S datasheet](https://widora.cn/_media/zh/st7789s.pdf#page=219)
specifies an 18-bit reset default and `COLMOD (0x3a) = 0x05` for 16-bit MCU
input. Ex5 adds only that command before the first frame; whether this explains
all the display corruption still needs a physical test.

The image changes only `FLIPBOOT/zImage`. The ex4 device tree, U-Boot, root,
launcher, storage and modules are unchanged. Linux remains 6.18.68 with the
same configuration, exported module symbols and version.

## Test without reflashing

Only use this on a test card already running **dev11-ex4**, or dev11-ex3 with
the **ex4 DTB** installed. Keep a backup of its `FLIPBOOT/zImage` on your
computer, copy over the new `zImage` using exactly that name, eject, and
boot. Do not copy it onto the stable card. Existing settings and FLIPDATA stay
as they are. Alternatively, flash the full ex5 ZIP's IMG to a spare card
(flashing erases the selected card).

Look for one correctly colored, legible Welcome or Home screen. If the
image is still repeated or tinted, a photo helps distinguish format
from timing. This is not dev12.

## Build and package

Use the [Linux 6.18 build](../dev11-ex3/README.md) from this branch with
`KEEP_WORK=1`. Its kernel is `obj/arch/arm/boot/zImage` under the printed
build directory. Then run:

```sh
python3 experiments/dev11-ex5/repack.py Flip-v90-dev11-ex4.zip /path/to/zImage out-ex5
```

The repacker verifies the base ZIP hash, kernel image header, and readback
from the boot partition. It rejects changes to bytes outside FLIPBOOT.
