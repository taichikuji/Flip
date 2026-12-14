# Build Flip

This creates a development SD image for the **original Powkiddy V90**. It does not flash a drive and it does not require the console.

## One-command build

Run this on an x86-64 Linux host (tested on Debian 13). The host needs Bash, Python 3.11+, curl, dpkg-deb, standard coreutils, tar and xz. On a fresh Debian machine, install the bootstrap prerequisites if missing:

```sh
sudo apt-get update
sudo apt-get install -y ca-certificates curl python3 dpkg coreutils tar xz-utils
```

From a fresh checkout:

```sh
git clone https://github.com/taichikuji/Flip.git
cd Flip
./build.sh
```

The script downloads and checks SHA-256 for each input, extracts the image tools into an isolated temporary directory, builds and checks the filesystem, then leaves `Flip-v90-dev5.img` in the current directory and prints its checksum. See [testing the power menu](POWER-MENU.md). It does not run sudo, install packages globally, mount a disk, or overwrite an existing image. Allow around 2 GB of free space in the working temporary directory.

```sh
./build.sh --keep-work my-flip-v90.img
```

Without `--keep-work`, the downloaded packages and build workspace are removed on exit, including on failure. With the flag the script prints the directory it kept. If `/tmp` is small, set `TMPDIR` to an existing directory on a larger disk.

## What the build does

1. Reads the pinned MiyooCFW Beta 2 musl image and verifies the MBR layout and SPL signature. Reuses its SPL/U-Boot, kernel, board DTB, boot script and matching kernel modules.
2. Assembles a new 8 MiB boot FAT with the V90 profile. Builds Flip's own read-only root filesystem from `rootfs/`, using a pinned ARMv5-compatible Debian BusyBox.
3. Checks Btrfs and assembles the image with the loader at `0x2000`, BOOT at LBA 2048 and the 128 MiB root at LBA 18432. There is no swap or games partition. The raw image is 143,654,912 bytes.

The build starts from a clean checkout and needs no copy of an earlier Flip image. **It does not compile U-Boot, Linux or BusyBox from source on this milestone:** the pinned binaries are inputs, not build outputs. UUIDs and timestamps vary between builds. [Corresponding upstream sources and package versions](UPSTREAM.md).

## Flash with balenaEtcher

For the **original Powkiddy V90** only. This image is not for the V90S or Q90.

1. Download [`Flip-v90-dev5.zip`](https://github.com/taichikuji/Flip/releases/download/v0.0.1-dev.5/Flip-v90-dev5.zip) from the release, not GitHub's “Source code” ZIP. Extract `Flip-v90-dev5.img`. On macOS, you can verify it from the extracted folder with `shasum -a 256 -c SHA256SUMS.txt`.
2. Insert a spare microSD into the computer using a card reader. Back up anything on it: **flashing erases the entire selected card**. No need to format it first.
3. Open [balenaEtcher](https://etcher.balena.io/). Choose **Flash from file** and select the extracted `.img`. Under **Select target**, check the card's name and capacity before clicking **Flash!**. Wait for verification to finish.
4. Eject the card if it is still mounted. If macOS says it cannot read a partition, choose **Ignore**, not **Initialize**. macOS does not normally mount Flip's Linux root partition.

## First boot and shutdown

1. With the V90's physical power switch **OFF**, insert the microSD. Open the lid and slide the switch to **ON**. No USB cable or button combo is needed to boot.
2. Give it up to a minute for this first check. **Pass:** the screen shows `FLIP DEV5` and its Power menu. Follow the [button and power tests](POWER-MENU.md). The [audio test](AUDIO.md) plays a full-level tone. Start with the volume wheel at minimum. There is no music player or emulator yet.
3. **To shut down:** if you have the USB shell below, run `poweroff` there and wait for Linux to halt, then slide the physical switch to **OFF**. The screen may keep the last text on it. If you have no USB shell, use **Shut down** from the Power menu, then wait at least five seconds and slide the switch **OFF**. If the menu never appears, wait at least a minute before using the physical switch. The Linux root filesystem is read-only, but the bootloader can write to the boot partition during startup, so avoid cutting power mid-boot. Remove the microSD only with the switch **OFF**.

### Optional: check USB from a Mac

If the screen stays black, do this before calling it a failed boot. A USB shell can confirm that Linux started independently of the display.

1. On a trusted Mac, run these commands before and after connecting the V90 with a known **data** cable while it is on:

   ```sh
   ioreg -p IOUSB -w0
   ls /dev/cu.*
   ```

2. If a new serial port appears, open it with `screen /dev/cu.usbmodemXXXX 115200`, substituting the actual port. Press Enter, then run `uname -r` and `cat /etc/os-release`. This is a local root shell without a password; connect only to a trusted machine.
3. Record what you saw: boot text, boot logo only, backlight only, or no display; and whether a USB port or a shell appeared. No new USB device by itself does not prove that the V90 did not boot.

The image was checked offline. Dev3 boot, graphics, navigation, Restart and Shut down were verified on the original V90. Dev4’s physical speaker and headphone output still need a hardware test; host-side USB enumeration remains unverified.
