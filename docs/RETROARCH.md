# Games on the original Powkiddy V90

Test image for the original V90 only. Start with **Gearboy** for GB/GBC. Keep
the other [candidates](CORE-MATRIX.md) out until physical tests are available.
Reviewed b3bba7d. Current main 9bee5e3f5746417e439448a36330c7b02914f3bc
has the same Git tree (ad401c0723ce9547828948d23f0276ccbea18bd1).
The [kernel decision](KERNEL-REVIEW.md) keeps 5.15.141-miyoo-flip.

## Play and return

1. Copy your own uncompressed .gb or .gbc file into DATA/ROMs or a subfolder.
   Hidden entries and links are skipped. Avoid # in paths because RetroArch
   uses it for archive members. Finish USB transfers and select USB Off.
2. Open **Games**. Use Up/Down, Left/Right for pages, A to enter or play
   and B to go back. Use the D-pad, A/B, Start and Select in game.
3. Tap the centre key for RGUI. Save State and Load State use the selected
   slot. **Press R1 twice quickly** to quit to the Games tile. Wait for
   Home before using Start to shut down. Wait for safe removal before
   moving the physical switch. Cutting power during a game risks data loss.

The first run seeds DATA/RetroArch/retroarch.cfg. To reset controls, rename
that file with the system off using a card reader. SRAM and states mirror
the full filename, e.g. for ROMs/GB/Test.gb look in
`RetroArch/saves/GB/Test.gb/Test.srm` and `RetroArch/states/GB/Test.gb/`.
Moving or renaming a ROM changes its save location. An automatic state is
written on clean exit. Automatic reload is off so SRAM progress takes effect.
Use Games to switch titles because each launch selects those two directories.

Gearboy starts without a BIOS. When boot ROMs are enabled, only the
selected model needs a file in DATA/RetroArch/system. The file extension
filters the picker. [Cartridge.cpp](https://github.com/drhelius/Gearboy/blob/49438e4f90de9203615aeba2a0ef6362fe8144d9/src/Cartridge.cpp#L579)
tests byte 0x143 for exactly 0x80 or 0xc0 (cgb_boot.bin). Other values
select dmg_boot.bin. [Forced DMG](https://github.com/drhelius/Gearboy/blob/49438e4f90de9203615aeba2a0ef6362fe8144d9/src/GearboyCore.cpp#L189)
always uses monochrome. The Advance option retains the header decision.
Within Flip's default paths, game and folder .opt files take precedence
over Gearboy.opt in RetroArch/.retroarch/config/Gearboy. The fallback is
RetroArch/retroarch-core-options.cfg. To recover, supply the requested file
or set the relevant bootrom option to Disabled in the indicated file.
Custom paths and hand-written config includes are outside this preflight.

## Why this build

The [Beta 2 recipe](https://github.com/MiyooCFW/buildroot/tree/fc489c06805c6e818c30a2e19664a2a6246d7f3e/package/retroarch)
uses Makefile.miyoo, a staged SDL toolchain and strip. Its five patches adjust
the sysroot, disable VSync and forced aspect by default, select SDL and
Miyoo bindings, reduce requested latency to 64 ms and avoid double polling
while fixing menu keys. The [core recipe](https://github.com/MiyooCFW/buildroot/tree/fc489c06805c6e818c30a2e19664a2a6246d7f3e/package/libretro-gearboy)
uses platforms/libretro with platform=miyoo. On musl MAIN the wrapper runs
`/mnt/emus/retroarch/retroarch -L gearboy_libretro.so "$1"`. Cores live
under .retroarch/cores. No separate V90/Q90 config files were found there.
[Setup notes](https://docs-miyoo.readthedocs.io/stable/RetroArch-Setup/)
show shared and per-core configurations. Both profiles use layout 1 but
the V90 keypad variant is 5 and Q90 is 6. Flip maps physical X to Shift,
Y to Space and reserves Backspace (R1) for exit. Test the actual V90.

The [Jahed guide](https://jahed.dev/2022/01/25/improving-powkiddy-v90-ux/)
returned HTTP 403. Its [companion script](https://github.com/jahed/powkiddy-v90/blob/4ca396754698adba6079b005ebc8627e30e81bd4/rootfs/etc/main)
and Beta 2 history wrapper illustrate direct content launch and a menu fallback.
Flip keeps its own boot flow. The launcher waits for the existing Explorer
USB gate. A read-only picker passes one quoted relative path to the SDL
supervisor, which grants the DATA group only for the game runner and
restores the console and device modes afterwards.

[Image assembly](../scripts/build.py) verifies the archive, partition layout
and both ELF hashes, then copies only those two MAIN binaries into SYSTEM.
The pinned 1.16 frontend accepts -s/-S for per-launch directories. With no
core info database, core_info_savestate_bypass must be enabled for this tested
core. Without it, the probe produced SRAM but no automatic state.
See [source, license and publication requirements](../licenses/RetroArch.md).

## Reproduce on Linux

Use [build prerequisites](BUILD.md), static qemu-arm and the host test dependencies.
Run from a clean checkout in Bash, with a new output and scratch directory.

```bash
set -eu
./tests/host.sh
mkdir -p dist
./build.sh --keep-work dist/games.img
# Set work to the absolute retained directory printed above.
: "${work:?set work first}"
export PATH="$work/tools/zig-x86_64-linux-0.15.2:$work/tools/usr/bin:$work/tools/usr/sbin:$PATH"
export LD_LIBRARY_PATH="$work/tools/usr/lib/x86_64-linux-gnu:$work/tools/lib/x86_64-linux-gnu"
img=$PWD/dist/games.img
scratch=$(mktemp -d)
root=$scratch/system
python3 tests/test_rootfs_image.py "$img"
dd if="$img" of="$scratch/root.btrfs" bs=1M skip=9
mkdir "$root"
unshare -r btrfs restore -mS "$scratch/root.btrfs" "$root"
python3 tests/test_games_arm.py "$root" "$work/tools/usr/include"
python3 tests/test_games_flow.py "$root" "$work/tools/usr/include"
for app in launcher menu; do
    python3 tests/test_$app.py qemu-arm -cpu arm926 "$root/bin/flip-$app"
done
python3 tests/test_storage.py "$img" "$root/bin/flip-storage" "$(command -v qemu-arm)" "$root" "$work/tools/usr/bin"
python3 tests/test_mtp_arm.py "$root"
bash tests/terminal.sh "$root" "$work/tools/usr/include"
```

[Music ARM procedure](KERNEL-REVIEW.md#reproduce-outside-the-checkout).
The host suite covers 96 header/extension/model/BIOS combinations plus
option overrides and missing paths. ALSA tests use tests/alsa-null.conf.

**Direct QEMU** runs the restored ARM frontend and core four times with
SDL dummy and isolated ALSA null. A writes 0x42 into the probe's second
SRAM byte. The cold-start counter reads 0, 1, 1 after loading the automatic
state, then 0 for GBC. The exit event is a simulated double R1.

**Launcher flow** compiles the actual launcher and Explorer for the host
with simulated display and keypad. It redirects the restored shell scripts
to disposable DATA and substitutes QEMU for device grants and supervision.
It exercises Games, selection, empty ROM, missing core and BIOS recovery,
a monochrome cartridge renamed .gbc with GBC boot enabled, A, automatic
save and reload, R1 exit, Home navigation, and separate saves for two
identically named files. Physical permissions, manual RGUI slots, VT
restoration and safe power cycling still need a V90.

## Hardware gate for Iván and Mimitchi

1. On a spare original V90 card record the image SHA, kernel, clock,
   brightness and volume. Generate CC0 content with
   `python3 tests/gb_probe.py Probe.gb` and repeat for Probe.gbc.
   Use internal boot. Verify MTP blocks Games, then turn USB off.
2. Check both probes and one licensed scrolling game per model. Exercise
   D-pad, A/B, X/Y, Start, Select, centre, shoulders and R1 exit ten times.
   Save and load manual slot 1. Change a setting, quit, hash the state and
   SRAM, shut down normally, wait for the safe signal and power cycle.
   Compare files before relaunch, check settings and load slot 1.
3. For each hashed game run three 10-minute sessions after 30 s warmup.
   Film `fps_show = "true"`, sample every second, report median/min FPS
   and time below 95% of nominal. Record headphones at 48 kHz, count gaps
   over 20 ms in the probe tone and note game glitches separately.
   Over [serial](USB.md) log every second with the following command.
   Report peak VmHWM and minimum MemAvailable in KiB.

```sh
while true; do
    cat /proc/uptime
    busybox grep MemAvailable /proc/meminfo
    for p in /proc/[0-9]*; do
        [ "$(cat "$p/comm" 2>/dev/null)" = retroarch ] || continue
        busybox grep -E 'VmRSS|VmHWM' "$p/status"
    done
    sleep 1
done
```

4. Play, pause, seek and blank/wake Music. Repeat the [MTP round trip](USB.md)
   with hash verification, then check shutdown after success and BIOS failure.
