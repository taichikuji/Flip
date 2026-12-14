# Upstream sources used by Flip

| Input | Source |
|---|---|
| MiyooCFW 2.0.0 Beta 2 | [Release](https://github.com/TriForceX/MiyooCFW/releases/tag/2.0.0-beta-2) and [pinned release tree](https://github.com/TriForceX/MiyooCFW/tree/67298a0d2d6960aee62bfe66d753f9aff36bda3d) |
| SPL / U-Boot | [Source](https://github.com/MiyooCFW/uboot/tree/8b607b00bd13a828e61e9d14839037b36772ab0d) and [V90 build configuration](https://github.com/MiyooCFW/uboot/blob/8b607b00bd13a828e61e9d14839037b36772ab0d/configs/miyoo_defconfig) |
| Linux 5.15.141-miyoo, DTB and modules | [Source](https://github.com/MiyooCFW/kernel/tree/437e6d57f136f50678c2327cc9d6200b44df9a28) and [kernel config](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/arch/arm/configs/miyoo_defconfig) |
| U-Boot script and original image layout | [Buildroot board directory](https://github.com/MiyooCFW/buildroot/tree/fc489c06805c6e818c30a2e19664a2a6246d7f3e/board/miyoo) |
| BusyBox static 1:1.37.0-6+b9, armel | [Debian source and packaging](https://sources.debian.org/src/busybox/1%3A1.37.0-6/) and [copyright notice](BUSYBOX-COPYRIGHT.txt) |

From dev3, boot binaries come from the musl `.img` inside the upstream release archive (dev0–dev2 used the uClibc variant). The boot binaries are extracted from the upstream release artifact, whose hash is recorded in `build.sh` and `build.py`. The source revisions are the release tag's gitlinks; byte-for-byte recompilation of those binaries has not been verified. See [MiyooCFW's upstream build guide](https://github.com/TriForceX/MiyooCFW/wiki/Build-Image-and-SDK) for the kernel/bootloader toolchain setup. For an upstream source build, check out the pinned release with submodules and pin the dependency commits explicitly instead of following the moving branch names in the old defconfigs. This is separate from Flip's tested image assembly process.

Original components remain under their upstream licenses. The upstream releases and source links are provided alongside the image; no license change is implied.

The dev2 power menu is compiled with the checksum-pinned [Zig 0.15.2 toolchain](https://ziglang.org/download/). Input mapping follows [the V90 keypad driver](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/drivers/input/keyboard/miyoo_kbd.c).
