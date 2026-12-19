# Build Flip

This creates a development SD image for the **original Powkiddy V90**. It does not flash a drive and it does not require the console.

## One-command build

Run this on an x86-64 Linux host (tested on Debian 13). The host needs Bash, Python 3.11+, curl, dpkg-deb, standard coreutils, tar, xz, bzip2 and Make. On a fresh Debian machine, install the bootstrap prerequisites if missing:

```sh
sudo apt-get update
sudo apt-get install -y ca-certificates curl python3 dpkg coreutils tar xz-utils bzip2 make gcc flex bison m4 bc kmod patch util-linux
```

From a fresh checkout:

```sh
git clone https://github.com/taichikuji/Flip.git
cd Flip
./build.sh
```

The script downloads and checks SHA-256 for each input, extracts the image tools into an isolated temporary directory, builds and checks the filesystem, then leaves `dist/Flip-v90-dev.img` relative to the current directory and prints its checksum. See [testing the power menu](POWER-MENU.md) and [launcher checks](LAUNCHER.md). It does not run sudo, install packages globally, mount a disk, or overwrite an existing image. Allow at least 5 GB of free space in the working temporary directory.

```sh
./build.sh --keep-work my-flip-v90.img
```

Without `--keep-work`, the downloaded packages and build workspace are removed on exit, including on failure. With the flag the script prints the directory it kept. If `/tmp` is small, set `TMPDIR` to an existing directory on a larger disk.

## Compact 1.0 test candidate

Use the same host prerequisites plus the SDK requirements in
[the Games recipe](RETROARCH.md#build-experimental-retroarch-and-gpsp-binaries-from-source).
Use a new output name or an empty dist directory.

```sh
JOBS=3 ./build.sh --candidate
(cd dist && sha256sum -c Flip-v90-candidate.img.xz.sha256)
scripts/games-sources.sh dist/games-inputs --gpsp
```

This opt-in profile produces `dist/Flip-v90-candidate.img`, its `.xz`,
`.xz.sha256` and `.binaries` manifest. It takes the standard frontend,
Gambatte and Gearboy, then adds the hash-checked gpSP 4 MiB built from
source. The comparison frontend and 32 MiB variant built by that recipe
stay out of SYSTEM. No older Flip image is needed. The last command requires
Git and stages the Games inputs only. Keep the candidate private until
[the release gates](RELEASE-1.0.md) pass. For the VM command below, substitute
`dist/Flip-v90-candidate.img.xz` and a fresh test directory.
The older offline GBA assembler targets a different, fixed base image.

## Before uploading a public image

Run `python3 scripts/check-games-licenses.py --public-core-preflight EXTRACTED-SYSTEM`
on SYSTEM extracted from the **exact final artifact**, not on the input files.
It compares the installed core files and catalog and rejects held, restricted,
unknown, or unrecognized builds. A passing core check does not cover kernel,
boot files, the rest of SYSTEM, corresponding sources, or relinking materials.
See the [distribution checklist](../licenses/RetroArch.md).

## Compact V90 bundle for private testing

From the checkout root, with the prerequisites above, run one command.

```sh
./build.sh --bundle
```

This checks the raw image with `tests/test_rootfs_image.py` and leaves four
files under `dist/`. Use an empty destination or pass a new `.img` filename.

| File | Contents |
| --- | --- |
| `Flip-v90-dev.img` | 137 MiB compact image for a clean install |
| `Flip-v90-dev.img.xz` | The same image compressed with XZ |
| `Flip-v90-dev.img.xz.sha256` | Verify with `(cd dist && sha256sum -c Flip-v90-dev.img.xz.sha256)` |
| `Flip-v90-dev.img.binaries` | SHA-256 per ELF file, including modules, libraries and cores, plus kernel, DTB, boot script and the loader gap (bytes 512 through 1048575). Symlinks are omitted. |

The bundle fixes the compact 128 MiB SYSTEM layout and the normal panel
configuration. It builds the kernel, Flip programs, BOOT and SYSTEM from
the checkout and pinned inputs. The 70-core selection matches dev.28.
67 cores come from MiyooCFW Beta 2. The builder downloads the
[dev.28 archive](https://github.com/taichikuji/Flip/releases/tag/v0.0.1-dev.28),
checks its SHA-256 and extracts only gpSP, PicoDrive, Snes9x 2002 and the
accompanying license notices. Those binaries differ from stock. Each core is
checked before packaging. The build still requires that archive to be
available. Keep this bundle private per the [distribution notes](../licenses/Beta2.md).
Plain `./build.sh` still builds the standard two-core image.

To exercise the compressed result, install `mtools` and follow the
[VM prerequisites](V90-VM.md#1-build-the-lab-kernel-once). Use a new directory
for the test cards, UART logs, boot checkpoints and screen captures.

```sh
tests/v90-vm/build-kernel.sh .vm-squashfs squashfs  # once
python3 tests/v90-vm/compact.py dist/Flip-v90-dev.img.xz .vm-squashfs /tmp/flip-cycles
```

The runner boots normal init on a 512 MiB virtual card and checks the blank
P3 header before the final A press. It boots the saved card again, checks
active swap in the guest kernel log, types a file in Explorer and shuts down
from Home. It boots that card a third time and checks the bytes after another
shutdown. The lab kernel replaces U-Boot and the device kernel in QEMU only.
Physical SD, LCD, audio and power behavior still need a V90.

## What the build does

1. Reads the pinned MiyooCFW Beta 2 musl image and verifies the MBR layout and SPL signature. Reuses SPL/U-Boot and the board DTB, changing only the backlight levels to add 5% steps. [The kernel builder](../kernel/build.sh) builds Linux and matching modules with MULTIUSER enabled so apps can drop privileges. Flip packages its own boot script from `scripts/boot.cmd`, which retains the V90-specific arguments from U-Boot and sets `rootfstype=squashfs`.
2. Assembles a new 8 MiB boot FAT with the V90 profile. Extracts the hash-checked RetroArch, Gambatte and Gearboy files from MAIN for the standard image. Builds Flip's own read-only root filesystem from `rootfs/`, using a pinned ARMv5-compatible Debian BusyBox. Builds [Flip Music](MUSIC.md) with the pinned fixed-point mpg123 decoder and the existing ALSA runtime.
3. Packs SYSTEM as SquashFS with LZ4 and 64 KiB blocks, recording all files as root-owned without changing host ownership. Btrfs tools are only used to read the upstream Miyoo image; the Flip kernel has no Btrfs support. The loader stays at `0x2000`, BOOT at LBA 2048, and SYSTEM at LBA 18432, padded to the same 128 MiB (320 MiB with `FLIP_PARITY=1`). The raw image ends at SYSTEM. The MBR reserves 256 MiB for swap (P3). [First boot](STORAGE.md) initializes swap and creates DATA (P4) after confirmation.

The default raw image is **137 MiB** (143,654,912 bytes), or 329 MiB with
`FLIP_PARITY=1`. Omitting the empty swap area reduces the number of bytes to
write. XZ already compresses zeros efficiently, so download sizes change little.

For the previous full layout, run `FLIP_COMPACT=0 ./build.sh` with `mkswap`
available. This includes the swap header and padding through the first
4 KiB of the future DATA partition (412,094,464 bytes total for standard).
Both variants require a clean flash to a spare or backed-up card.

The build starts from a clean checkout and needs no copy of an earlier Flip image. U-Boot and BusyBox come from pinned binaries. UUIDs and timestamps vary between builds. [Corresponding upstream sources and package versions](UPSTREAM.md).

## Flash with balenaEtcher

For the **original Powkiddy V90** only. This image is not for the V90S or Q90.

1. Download the Flip image ZIP from [GitHub Releases](https://github.com/taichikuji/Flip/releases), not GitHub's “Source code” ZIP. Extract the `.img`. New release ZIPs contain only that image; compare its SHA-256 with the value on the release page (`shasum -a 256 Flip-v90-devX.img` on macOS, with the actual image filename). Older releases may include `SHA256SUMS.txt`.
2. Insert a spare microSD into the computer using a card reader. Back up anything on it: **flashing erases the entire selected card**. No need to format it first.
3. Open [balenaEtcher](https://etcher.balena.io/). Choose **Flash from file** and select the extracted `.img`. Under **Select target**, check the card's name and capacity before clicking **Flash!**. Wait for verification to finish.
4. Eject the card if it is still mounted. If macOS says it cannot read a partition, choose **Ignore**, not **Initialize**. macOS does not normally mount Flip's Linux root partition.

## First boot and shutdown

1. With the V90's physical power switch **OFF**, insert the microSD. Open the lid and slide the switch to **ON**. No USB cable or button combo is needed to boot.
2. Follow the first-boot storage setup and flip the power switch OFF then ON when prompted. Once Home returns, use Settings → Shut down before moving the microSD back to the computer. Put local MP3s into `DATA/Music`, then boot and choose **Apps → Music**. Start with the physical volume wheel low. Test pause/resume, shoulder shortcuts, mapping persistence and speaker/headphone playback on the real device.
3. **To shut down**, press **Start** on Home and confirm. Wait for the shutdown screen to go dark or display the safe removal message, then slide the switch **OFF**. If cleanup fails, the screen stays on with a warning. If the menu never appears, wait at least a minute before using the physical switch. The Linux root filesystem is read-only, but the bootloader can write to the boot partition during startup, so avoid cutting power mid-boot. Remove the microSD only with the switch **OFF**.

See [USB bring-up](USB.md) for the optional serial console, file transfer and diagnostics.
See [first-boot storage setup](STORAGE.md) for the manual power cycle and file-copy test.

## Image ownership check

Run `python3 tests/test_rootfs_image.py dist/Flip-v90-dev.img` with
`mtools` and `unsquashfs` on PATH (both in the retained build tools). It
checks the MBR, the swap reservation, the header on full images, the packed boot script, SquashFS settings, every inode owner
and the modes needed by apps, without mounting the image.

## Linux host checks

Run `./tests/host.sh` as a regular user with Bash, Python 3, GCC, FFmpeg,
ALSA, zlib and mpg123 development files (Debian packages
`ffmpeg libasound2-dev libmpg123-dev zlib1g-dev`). It builds in a temporary directory,
feeds ARM32 events to native preview binaries, exercises the shell scripts
with fixtures, and plays generated MP3s into ALSA's null sink. It does not
test the target ABI, SD partitioning or physical devices. For ARM checks,
see [the architecture map](ARCHITECTURE.md#tests-and-hardware-checks).

## Original IPK smoke test

Use the [original GMU and Reader packages](LAUNCHER.md#miyoocfw-homebrew),
Zig 0.15.2, static qemu-arm, the zlib headers extracted from the armel
development package in build.sh, and an empty test directory. From the
repository run the following with the paths adjusted to your downloads.

```sh
dd if=dist/Flip-v90-dev.img of=root.squashfs bs=1M skip=9
unsquashfs -d root root.squashfs
bash tests/homebrew/target.sh root zlib/usr/include gmu-miyoo-m1_musl.ipk reader_musl.ipk
```

The test uses a disposable copy of the restored image. An ARM test harness
exercises the launcher scanner, pinned package descriptor and importer as
UID 1002. It substitutes QEMU at exec, SDL dummy drivers and a synthetic
Menu key. It checks both frames, clean exit and a missing SDL diagnostic.
Device grants, VT restoration and sound on the speaker need a V90.

## Terminal, Explorer and transfer checks

For an image built with `--keep-work`, set `work` to the printed build
directory. Use a clean restored `root` as above, static qemu-arm on PATH,
and run as an ordinary user. These tests use private directories.

```sh
export PATH="$work/tools/zig-x86_64-linux-0.15.2:$work/tools/usr/bin:$work/tools/usr/sbin:$PATH"
export LD_LIBRARY_PATH="$work/tools/usr/lib/x86_64-linux-gnu:${LD_LIBRARY_PATH:-}"
bash tests/terminal.sh root "$work/tools/usr/include"
python3 tests/test_mtp_arm.py root
python3 tests/test_storage.py dist/Flip-v90-dev.img root/bin/flip-storage "$(command -v qemu-arm)" root "$work/tools/usr/bin"
zig cc -target arm-linux-musleabi -mcpu=arm926ej_s -Os -static -Isrc \
    tests/test_explorer.c src/{editor,screen,theme,battery,keypad}.c -o "$work/test-explorer"
mkdir "$work/empty"
qemu-arm -cpu arm926 "$work/test-explorer" "$work/empty"
```

The terminal test sends key events through st-sdl to the ARM BusyBox shell
on a Linux PTY. The responder test sends MTP packets through socket pairs
in place of FunctionFS endpoints. It reads the upload back after restarting
the responder. The storage test independently exercises FAT32 images. Use
[the V90 checklist](USB.md#original-v90-checks-for-mimitchi-and-iván) for
USB enumeration, SD persistence and the physical controls.
