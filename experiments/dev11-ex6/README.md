# Flip dev11-ex6: test ST7789S color polarity

The original V90 showed a single, readable Home screen with ex5, so keep
its RGB565 input format and timings. In the photo the dark background and
light lettering trade brightness, and the yellow-green highlight appears
blue. That matches inverted colors better than red/blue channel swapping.

Test one change: use the [ST7789S](https://widora.cn/_media/zh/st7789s.pdf)
`INVON (0x21)` command instead of `INVOFF (0x20)`. This changes the panel's
output polarity, not framebuffer pixels, RGB/BGR order, bootloader, DTB,
userspace or storage. The color result still needs testing on hardware.

## Test without reflashing

On the same test card already running ex5, back up `FLIPBOOT/zImage` to
your computer, replace it with this release's `zImage`, eject, then boot.
Keep the ex4 DTB in place. In Flip Original, Home should have a dark green
background, light text, and a yellow-green selected tile. If the colors are
still wrong, take a photo. Copy back the saved ex5 kernel to roll back.

## Build and package

Build the [6.18.68 kernel](../dev11-ex3/README.md) from this branch with
`KEEP_WORK=1`. Repack the published ex5 ZIP with the new kernel:

```sh
python3 experiments/dev11-ex6/repack.py Flip-v90-dev11-ex5.zip /path/to/zImage out-ex6
```

The repacker checks the base ZIP hash, kernel image header, FAT readback
and that no bytes outside FLIPBOOT changed.
