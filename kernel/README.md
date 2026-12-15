# V90 kernel

Flip keeps the pinned Miyoo 5.15.141 source, SPL/U-Boot and device tree.
`build.sh` verifies the source and GCC archives, then calls `kernel/build.sh`.
Flip enables `CONFIG_MULTIUSER` so users and groups work, including dropping
privileges before running user scripts or reading media. The image builder
requires the matching `5.15.141-miyoo-flip` kernel and modules.


On boot, the ST7789S module paints the same artwork as U-Boot into both
RGB565 pages before scanout. The build generates the module's artwork from
`scripts/splash.py`; a separate bitmap does not have to be maintained. Panel
reset timing is unchanged and the LCD handoff still needs a physical V90 check.
