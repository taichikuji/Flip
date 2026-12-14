# Build Flip dev0

This creates a development SD image for the **original Powkiddy V90**. It does not flash a drive and it does not require the console.

## One-command build

Run this on an x86-64 Linux host (tested on Debian 13). The host needs Bash, Python 3.11+, curl, dpkg-deb, and standard coreutils. On a fresh Debian machine, install the bootstrap prerequisites if missing:

```sh
sudo apt-get update
sudo apt-get install -y ca-certificates curl python3 dpkg coreutils
```

From a fresh checkout:

```sh
git clone https://github.com/taichikuji/Flip.git
cd Flip
./build.sh
```

The script downloads and checks SHA-256 for each input, extracts the image tools into an isolated temporary directory, builds and checks the filesystem, then leaves `Flip-v90-dev0.img` in the current directory and prints its checksum. It does not run sudo, install packages globally, mount a disk, or overwrite an existing image. Allow around 2 GB of free space in the working temporary directory.

```sh
./build.sh --keep-work my-flip-v90.img
```

Without `--keep-work`, the downloaded packages and build workspace are removed on exit, including on failure. With the flag the script prints the directory it kept. If `/tmp` is small, set `TMPDIR` to an existing directory on a larger disk.

## What the build does

1. Reads the pinned MiyooCFW Beta 2 uClibc image and verifies the MBR layout and SPL signature. Reuses its SPL/U-Boot, kernel, board DTB, boot script and matching kernel modules.
2. Assembles a new 8 MiB boot FAT with the V90 profile. Builds Flip's own read-only root filesystem from `rootfs/`, using a pinned ARMv5-compatible Debian BusyBox.
3. Checks Btrfs and assembles the image with the loader at `0x2000`, BOOT at LBA 2048 and the 128 MiB root at LBA 18432. There is no swap or games partition. The raw image is 143,654,912 bytes.

The build starts from a clean checkout and needs no copy of an earlier Flip image. **It does not compile U-Boot, Linux or BusyBox from source on this milestone:** the pinned binaries are inputs, not build outputs. UUIDs and timestamps vary between builds. [Corresponding upstream sources and package versions](UPSTREAM.md).

## Testing on the console

Use a spare microSD. Grabbing a source ZIP from GitHub does not give you a flashable image; download the named release asset or build the `.img` above. Write the extracted `.img` to that card with your usual disk image writer. **This erases the selected card.** Do not select an internal drive and do not use a V90S or Q90 for this image.

Expected display: `FLIP dev0` and `V90: Linux booted`. With a known data cable, check for a new serial device on the host. On macOS:

```sh
ioreg -p IOUSB -w0
ls /dev/cu.*
```

If the port appears, open it at 115200 baud and try `uname -r` or `cat /etc/os-release`. The development cable opens a root shell without a password. Connect only to a trusted machine. The image has no network services. Physical boot, display and USB enumeration are still unverified.
