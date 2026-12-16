# Games on the original Powkiddy V90

Test image for the original V90 only. Start with **Gearboy** for GB/GBC. Keep
the other [candidates](CORE-MATRIX.md) out until physical tests are available.
The first checkout was a18b11b2116823b7d038230383d7a2633a3685d2. The subsequent
documentation update e9997157c8d23b36d99517f4dda0387b180608df is included.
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

Gearboy needs no BIOS by default. If explicitly enabled in
`RetroArch/.retroarch/config/Gearboy/Gearboy.opt`, supply your own
`RetroArch/system/dmg_boot.bin` or `cgb_boot.bin` as appropriate.
Disable both boot ROM options for the tests. No games, BIOS, updater
download or other firmware installation is needed to bring up the menu.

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
for app in launcher menu; do
    python3 tests/test_$app.py qemu-arm -cpu arm926 "$root/bin/flip-$app"
done
python3 tests/test_storage.py "$img" "$root/bin/flip-storage" "$(command -v qemu-arm)" "$root" "$work/tools/usr/bin"
python3 tests/test_mtp_arm.py "$root"
bash tests/terminal.sh "$root" "$work/tools/usr/include"
```

[Music ARM procedure](KERNEL-REVIEW.md#reproduce-outside-the-checkout).
The host suite covers the picker, paths, errors, USB exclusion and return
status separately. The ARM test runs the restored frontend and core on
a host kernel with SDL dummy, simulated double R1 and ALSA null. Four runs
gave SRAM byte zero values 0, 1, 1 after state reload and 0 for a same-name
color cartridge. This does not exercise the physical framebuffer, keypad,
device permissions, shutdown or the complete launcher chain on hardware.

## Hardware gate for Iván and Mimitchi

1. Use a spare backed-up card and [first boot steps](BUILD.md). Record the
   image hash, uname -r, SD model, battery, brightness, volume and CPU clock.
   Generate CC0 test content outside the image with
   `python3 tests/gb_probe.py Probe.gb` and repeat for Probe.gbc. Record
   sha256sum for both and copy to DATA/ROMs/GB. These synthetic probes omit
   vendor logos and require internal boot. Start with low headphone volume.
2. With MTP active confirm Games refuses entry. Turn USB Off. Open each probe,
   verify the tone, hold A, B, Start and Select individually for the background
   change on GB, test D-pad navigation, X/Y and shoulders in RGUI's control
   settings, centre to resume, then two R1 taps. Repeat ten times. Reject
   stuck keys, blank screens, accidental power prompts or lost launcher input.
3. Enable Show Framerate in RGUI or set `fps_show = "true"` in the seeded
   config. For each probe and a separately licensed, hashed scrolling game
   run three 10-minute sessions after a 30-second warmup. Film the counter,
   transcribe every second and report median, minimum and time below 95% of
   nominal 59.73 Hz. Record headphone output at 48 kHz. Count unexpected
   gaps over 20 ms in the continuous tone and note clicks and desync separately.
   Report workload-specific results. The probe alone cannot establish gameplay.
4. Via [serial](USB.md), log the following once per second to the host before,
   during and after each run. Report max VmHWM, minimum MemAvailable, baseline
   and recovered values in KiB. Check dmesg for OOM, DMA and ALSA errors.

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

5. On fresh GB data, record a manual state in slot 1 and change an on-screen
   setting. Quit, check the SRAM first byte (0) and hash the manual state.
   Shut down from Home, wait for the safe signal and power cycle. Check the
   setting, load slot 1 and confirm the state hash remains intact. Separately
   do two cold launches without state reload and confirm SRAM increments
   modulo 256 on each exit. Verify the GBC sibling has separate data.
6. Play a local MP3 in Music, pause, seek, blank and wake. Repeat the
   [USB round trip](USB.md) and compare hashes. Verify shutdown after
   successful play and after a missing BIOS error. Report each failure and
   retain the card for diagnosis. Hardware results remain open.
