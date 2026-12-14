# V90 kernel

Flip keeps the pinned Miyoo 5.15.141 source, SPL/U-Boot and device tree.
`build.sh` verifies the source and GCC archives, then calls `kernel/build.sh`.
Flip enables `CONFIG_MULTIUSER` so users and groups work, including dropping
privileges before running user scripts or reading media. The image builder
requires the matching `5.15.141-miyoo-flip` kernel and modules.
