# V90 kernel

Flip keeps the pinned Miyoo 5.15.141 source, SPL/U-Boot and device tree.
`build.sh` verifies the source and GCC archives, then calls `kernel/build.sh`.
Flip enables `CONFIG_MULTIUSER` so users and groups work, including dropping
privileges before running user scripts or reading media. The image builder
requires the matching `5.15.141-miyoo-flip` kernel and modules.

The default build keeps the stock ST7789S driver. The Flip wordmark still
comes from U-Boot. A brief blank frame is possible before the first UI.
For panel diagnostics only, `FLIP_PANEL_SPLASH=1 ./build.sh panel.img`
applies the panel splash patch without changing the boot bitmap or tty1 timing.
Use a clean kernel workspace for each build.
