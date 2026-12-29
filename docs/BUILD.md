# Build Flip

This creates an SD image for the **original Powkiddy V90**. It does not flash a drive and it does not require the console.

## Local one-command build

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

This default command produces the small two-core local test profile, not
the 68-core public bundle.

The script downloads and checks SHA-256 for each input, extracts the image tools into an isolated temporary directory, builds and checks the filesystem, then leaves `dist/Flip-v90-dev.img` relative to the current directory and prints its checksum. It does not run sudo, install packages globally, mount a disk, or overwrite an existing image. Allow at least 5 GB of free space in the working temporary directory.

```sh
./build.sh --keep-work my-flip-v90.img
```

Without `--keep-work`, the downloaded packages and build workspace are removed on exit, including on failure. With the flag the script prints the directory it kept. If `/tmp` is small, set `TMPDIR` to an existing directory on a larger disk.

<a id="compact-10-test-candidate"></a>

## Compact three-core test image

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
Git and stages the Games inputs only. For the VM command below, substitute
`dist/Flip-v90-candidate.img.xz` and a fresh test directory.

## Optional core inventory diagnostic

`python3 scripts/check-games-licenses.py --public-core-preflight EXTRACTED-SYSTEM`
compares an extracted image's core files with the recorded inventory and
reports differences. For a rebuilt full bundle pass `--bundle-manifest`
with that build's `.binaries` file. It is an opt-in diagnostic,
not part of building or publishing. The [EightyOne source build](eightyone-external-firmware.md) can also
be run independently without building an image.

## Flip-only update using the verified v1.0.0 bundle

For launcher, settings, app, or other Flip-only changes, keep the exact 68
core binaries, metadata and notices from the checksum-verified v1.0.0
image. Recompile only affected Flip programs and replace the corresponding
root filesystem files. Preserve BOOT and kernel when they have not changed.
The packaged image must retain the 68-core inventory; compare the generated
binary manifest with the stable reference, for example:

```sh
diff <(grep "  SYSTEM/usr/lib/libretro/" docs/release-audit/v1.0.0/Flip-v90-v1.0.0.img.binaries) \
     <(grep "  SYSTEM/usr/lib/libretro/" dist/Flip-v90-dev.img.binaries)
```

An empty diff is required for a Flip-only update. Test the final image
geometry and checksum; use the [physical checklist](../checklist.md) for
hardware observations. Development prereleases enable those tests.

## Independent compact V90 bundle build

Use this optional full source-build route when independently rebuilding the
bundle or explicitly changing cores. It is not required for Flip-only updates.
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
the checkout and pinned inputs. The explicit [bundle selection](../scripts/bundle-cores.txt)
contains 68 cores: 51 unchanged Beta 2 cores, three v1.0.0 variants and
fourteen rebuilt from their pinned sources. 2048 uses the existing MIT-licensed
TIC-80 font. EightyOne, Cap32, RACE, Theodore and vecx keep their emulators
and original firmware-dependent behavior, but require user-provided firmware
instead of including it in the core. See [external firmware](external-core-firmware.md).
Seven additional cores are rebuilt to preserve functionality and handle missing
or malformed inputs safely. See [core validation](CORE-VALIDATION.md).
blueMSX is restored from its pinned source with user-supplied machine firmware and cartridge samples.
Only XRick and REminiscence are not in the distributable bundle.
The two-core and three-core profiles are independent. The 70-core parity mode is for local comparison only.

The builder downloads the [v1.0.0 archive](https://github.com/taichikuji/Flip/releases/tag/v1.0.0),
checks its SHA-256 and extracts only gpSP, PicoDrive, Snes9x 2002 and the
accompanying notices. Those binaries differ from stock. Each imported core
is checked before packaging; the fourteen rebuilt cores are built locally from the pinned sources.
This is the same 68-core selection validated on the original V90 before release. See [Testing](TESTING.md) for the scope of the physical checks.

## Personal 70-core image

Use a compact [local parity image](BETA2.md) to supply XRick and
REminiscence to a freshly built bundle. Use separate output paths.

```sh
FLIP_PARITY=1 ./build.sh dist/parity.img
python3 scripts/restore-local-cores.py dist/Flip-v90-dev.img \
    dist/parity.img dist/Flip-v90-personal.img
```

The restore script runs offline, verifies both imported binary and metadata hashes,
leaves both input images intact and carries over every newer rebuild. The resulting
70-core image is for personal use, not redistribution. The two imported
engines still require the original game data. XRick's author describes the
license as being in the spirit of GPL; the pinned REminiscence engine revision
postdates the explicit GPL grant in version 0.2.1. No broader grant is assumed.

## Build and stage matching source inputs for an independent rebuild

Use this route when staging an independent bundle build or changed upstream
components, rather than recreating the unchanged v1.0.0 core review.
Run this from a clean committed checkout on the same supported Linux build
host, with enough extra space for the upstream source archives and Buildroot
legal-info downloads:

```sh
mkdir -p dist
scripts/build-release-inputs.sh dist/release-candidate
```

This stages the selected core sources and gitlinks (with pinned hashes and
primary notices), builds the bundle with those notices installed, retains
the actual build workspace, and stages the runtime sources, kernel config,
bootloader source, exact Flip revision and the matching binary manifest.
The staged directories are private build inputs, not public release assets.
For the source references see [Upstream sources](UPSTREAM.md#full-bundle-source-inputs).
No tag, release or image is uploaded by these commands.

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

For the full layout, run `FLIP_COMPACT=0 ./build.sh` with `mkswap`
available. This includes the swap header and padding through the first
4 KiB of the future DATA partition (412,094,464 bytes total for standard).
Both variants require a clean flash to a spare or backed-up card.

A standard build starts from a clean checkout and needs no copy of an earlier Flip image. U-Boot and BusyBox come from pinned binaries. UUIDs and timestamps vary between builds. [Corresponding upstream sources and package versions](UPSTREAM.md).

## Flash with balenaEtcher

See [the flashing and first-boot guide](GETTING-STARTED.md#flash-the-microsd).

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
see [Testing](TESTING.md).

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

For the persistence test, also install `dosfstools`, `squashfs-tools` and
the [VM prerequisites](V90-VM.md). Build the lab kernel there first.
Use the same restored root, zlib headers and original packages as above.

```sh
bash tests/homebrew/vm.sh root zlib/usr/include gmu-miyoo-m1_musl.ipk reader_musl.ipk .vm-squashfs
```

This boots a minimal test root twice with the same disposable VFAT card.
It uses the supervisor's IPK descriptor entry point, dummy SDL, simulated
keypad and sound nodes, a generated text file and a seeded playlist.
The MP3 entry only tests playlist handling. No audio decoding is measured.


## Bundle core ARM load and content checks

Build with `--bundle --keep-work` and set `work` to the retained directory.
After extracting the bundle SYSTEM, use the Zig toolchain from its build and
static `qemu-arm` to test all 68 selected cores against the actual target
libc. This catches unresolved symbols that a successful host build misses.

```sh
python3 tests/test_bundle_arm_load.py root
python3 tests/test_games_arm.py root "$work/tools/usr/include" --bundle-manifest dist/Flip-v90-dev.img.binaries
python3 tests/test_core_rejections.py root /path/to/libretro/headers
```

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
