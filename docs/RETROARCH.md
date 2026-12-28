# Games on the original Powkiddy V90

The [private comparison build](BETA2.md) includes the complete musl Beta 2
catalog. The standard image defaults to Gambatte for GB/GBC and keeps
Gearboy as an alternative. Both target the
original V90 and share the same launcher, USB gate and DATA layout.
The [kernel decision](KERNEL-REVIEW.md) keeps 5.15.141-miyoo-flip.

## Play and return

1. Copy your own uncompressed .gb or .gbc file into DATA/ROMs or a subfolder.
   Hidden entries and links are skipped. Avoid # in paths because RetroArch
   uses it for archive members. Finish USB transfers and select USB Off.
2. On Home, open **Game Boy** or **Game Boy Color**, choose a ROM, and
   press **A** to launch. Use the D-pad, A/B, Start and Select in game.
   Press **X** on a ROM for Game Options, or **X** on a system for System Options.
   Use Left/Right to change a setting and Start to save; B cancels. A starred
   setting is inherited. **Reset to defaults** discards the selected profile.
   Press **Y** to rebuild the catalog. Only consoles with recognized ROMs appear.
3. Tap the centre key for RGUI. Save State and Load State use the selected
   slot. Choose **Close Content** to quit back to the same selection. R1 is a
   game button, not an exit shortcut. Wait for
   Home before using Start to shut down. Wait for safe removal before
   moving the physical switch. Cutting power during a game risks data loss.

The first run seeds `DATA/RetroArch/retroarch.cfg` with aspect-preserving
point scaling and no direct exit key. The audio defaults are ALSA, nearest
resampling, 32,000 Hz output and 64 ms requested latency.

Flip restores defaults only for a missing or zero-byte file. If Games reports
**Check DATA/RetroArch/retroarch.cfg**, back up the file and check permissions
and incomplete lines. To start fresh, rename just that file and launch again.
Keep the saves and states folders. A file cut between complete settings can
look like a valid custom config.

For sessions that save global settings, RetroArch writes to a working copy
in the same directory. The preload flushes and syncs the writer, reads back
the same stream, checks its length and records a fingerprint only after a
successful close. Flip checks changed copies against that fingerprint, the
dump syntax, existing keys and the ordered paths of includes and references.
An unchanged copy needs no proof. Treat `.flip-session.cfg` as scratch.

Failures before rename leave the original in place. Flip syncs the directory
after rename. If that sync fails the new file may already be visible, and
VFAT cannot guarantee which changes survive a power cut. Check free space
and the card before retrying. This check cannot detect every hardware error
or distinguish a valid setting change from an unintended one.

SRAM and states mirror
the full filename, e.g. for Gambatte and ROMs/GB/Test.gb look under
`RetroArch/{saves,states}/.cores/gambatte/GB/Test.gb/`. Gearboy retains
its existing layout without a `.cores` directory.
Moving or renaming a ROM changes its save location. An automatic state is
written on clean exit. Automatic reload is off so SRAM progress takes effect.
Use Games to switch titles because each launch selects those two directories.

## Catalog and per-game profiles

Recognized cartridge extensions are grouped by console and listed once,
regardless of how many compatible cores are installed. For ambiguous formats
use a system folder, e.g. `DATA/ROMs/ps1` for CUE files, `DATA/ROMs/arcade` for
ZIP sets and `DATA/ROMs/segacd` for Sega CD discs. A folder or extension
identifies a candidate, not a verified ROM. When scanning, Flip creates
folders for installed systems without replacing existing paths. A complete
CUE hides only the BIN tracks it references in the same folder (including
names with spaces and multiple tracks). Incomplete or out-of-folder CUE
references do not hide files. Cores that run without content aren't listed.
Factory console mappings and core preferences are packaged
from [consoles.tsv](../scripts/consoles.tsv); they are not launcher code.

Flip reads a rebuildable cache on DATA and refreshes it in a worker at
startup, after switching out of MTP, and with Y. The cache and profile
files are separate. A scan does not block navigation; wait for it to finish
before launching or editing a profile. The scanner is bounded to 4,096
recognized entries, 12 levels of subfolders and 767-byte relative paths.
At the limit, Home and the game list show `4096 ROM limit reached`.
Further games can be absent from the list. The scan leaves the files intact.

By default, BIOS files use their normal core filenames in `DATA/BIOS`.
To choose an alternative, put the same filenames in a named subfolder
inside it (e.g. `DATA/BIOS/Personal/dmg_boot.bin`). The picker lists packs
with firmware filenames matching core metadata when available. Without
metadata it offers the folders without claiming compatibility. Selecting a
folder does not enable any core-specific BIOS option. RetroArch and the
core decide what to load. Flip supplies no BIOS files.

In **Games**, press **X** on a system or game and select **Display**:
- **Core Aspect** uses point sampling. The V90's SDL RS90 driver preserves
  the ratio of the incoming pixel dimensions, even when the core reports
  a different TV aspect. Fractional scaling can make thin strokes uneven.
- **Native Pixels**: centers the original pixels at 1×. On the V90 driver
  this does not upscale small frames and can crop frames larger than the screen.
- **Soft Aspect** (default for GB and GBC): blends selected neighboring pixels
  horizontally in the existing SDL driver and keeps the original proportions.
  It does not allocate an extra filter image or load a .filt. Compare with
  Core Aspect for crisp point scaling. Other systems can opt in.
- **GBA Mix (3:2)** (default for GBA): the RetroArch built-in
  [240×160 Mix filter](https://github.com/TriForceX/MiyooCFW/wiki/RetroArch-Setup#configuration)
  blends pixels at 320×213 and adds bars without stretching. It is included
  with Flip; no filter download is needed. If motion stutters or audio
  breaks up, compare the same scene with Core Aspect to rule out the filter.
- **Fill Screen** maps the picture to 4:3. **RetroArch Default** skips
  Flip's display preset and uses your RetroArch settings.

### Choosing a display mode

The [ARM capture tests](TESTING.md#display-presets-on-arm926) used a fresh
configuration. With that file, RetroArch Default matches Core Aspect.
Sizes below describe the tested scenes. Games can change resolution.

| System | Factory mode and output | When to change it for one game |
| --- | --- | --- |
| GB, GBC | Soft Aspect, 266×240 | Core Aspect gives harder edges. Native Pixels gives exact 160×144. |
| GBA | GBA Mix, 320×213 | Compare Core Aspect at the same size if the game stutters. |
| NES, SNES | RetroArch Default, 274×240 | Try Fill Screen for artwork drawn for a TV. Native Pixels at 256×224 avoids uneven text strokes. |
| Mega Drive | RetroArch Default, 320×224 | Keep the centered image for 320-wide games. Soft gave identical pixels here. |
| Master System | RetroArch Default, 320×240 | Native Pixels gives a smaller 256×192 picture. |
| Game Gear | RetroArch Default, 266×240 | Soft Aspect reduces uneven stroke widths. Fill makes the picture too wide. |
| PC Engine | RetroArch Default, 256×240 | Check each game's width before choosing Fill. |
| Arcade, experimental PS1 | RetroArch Default, varies | Keep the whole picture. Native Pixels can crop vertical boards. |

For 256×224 material, Fill at 320×240 matches SNES's reported 4:3 and
comes within about 2% of NES's reported 1.306. It also widens art drawn
for square pixels. Compare round objects and small letters before saving
a game preference.

The optional sixth field in [consoles.tsv](../scripts/consoles.tsv) selects
a shared preset from [display](../rootfs/etc/flip-retroarch/display) even
when systems share a core. An absent field means RetroArch Default.
Flip appends the chosen settings to the temporary session after any factory
core preset. Native user overrides still win in order of increasing priority
from core to content directory to game. Adjusted sessions use a disposable
copy of the global configuration.

**Edit on the SD card:** `DATA/Config/Games.ini` is the same file the X menu
writes. Use a system ID (e.g. `[gb]`) or a ROM path relative to
`DATA/ROMs` as a section. A ROM inherits its system profile, which inherits
the system's installed factory default. For example:

```ini
[gb]
core=gambatte
aspect=keep

[GB/Test.gb]
core=gearboy
bios=@
```

`bios=@` selects `DATA/BIOS`; a folder name selects a pack beneath it.
`aspect` accepts `default`, `keep`, `fill`, `pixel`, `soft`, or `mix` (GBA only).
Delete an option or use
**Reset to defaults** to inherit again. Stop USB file transfer before
playing or changing profiles from Flip. Switching cores does not migrate
saves: choose Gearboy again to continue an existing Gearboy save or state.
The normal first boot needs no configuration edits.


## Applying the MiyooCFW reference

MiyooCFW 2.0 Beta 2 includes separate per-core launchers and a shared
filter collection. The shipped scripts for Gambatte, PicoDrive, the two
Snes9x versions and PCSX ReARMed select a core; they do not enable a filter
with a per-core command-line config. The musl image contains both GBA
upscalers and 3×/4× Game Boy filters, but no dedicated 160×144-to-V90 filter.
Those Game Boy filters create a larger intermediate image than the V90
can display. Flip uses RetroArch's built-in 3:2 GBA Mix or the SDL driver's
single-pass horizontal Soft Aspect for GB/GBC instead.

- PicoDrive now precedes Genesis Plus GX for Mega Drive if installed,
  consistent with the [MiyooCFW recommendation](https://github.com/TriForceX/MiyooCFW/wiki/RetroArch-Setup#recommended-cores-by-systems).
  An explicit core preference wins. For an existing Genesis Plus GX save, select that core
  again; save files are kept in separate folders by core.
- Explicit shoulder bindings match Flip's V90 keypad: L1/R1 are
  Tab/Backspace and L2/R2 are Page Up/Page Down. The centre key opens
  RetroArch, not a shoulder key. A Mega Drive game that needs six buttons
  still needs a compatible pad type in its core options.
- Avoid fixed-input-size filters for games that change resolution. Check
  gameplay and audio before copying clock or frameskip settings from
  another firmware.
- See [upstream core references](../licenses/Beta2.md).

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
Y to Space and maps Backspace (R1) to the emulated R shoulder. Test the actual V90.

The [Jahed guide](https://jahed.dev/2022/01/25/improving-powkiddy-v90-ux/)
returned HTTP 403. Its [companion script](https://github.com/jahed/powkiddy-v90/blob/4ca396754698adba6079b005ebc8627e30e81bd4/rootfs/etc/main)
and Beta 2 history wrapper illustrate direct content launch and a menu fallback.
Flip Launcher replaces itself with flip-helper while a game runs. The helper
uses the shared DATA/MTP lock, grants the DATA group to the unprivileged game
runner and restores the console and device modes before returning to the
selection. Validation errors (missing core, unsupported extension) are
reported separately from an emulator exit code or signal. A SIGKILL is not
labelled as OOM unless the kernel log confirms it.

[Image assembly](../scripts/build.py) verifies the archive, partition layout
and ELF hashes. The default copies those two MAIN binaries into SYSTEM.
The pinned 1.16 frontend accepts -s/-S for per-launch directories. In the default build without
a core info database, core_info_savestate_bypass must be enabled for this tested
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
dd if="$img" of="$scratch/root.squashfs" bs=1M skip=9
unsquashfs -d "$root" "$scratch/root.squashfs"
python3 tests/test_config_save.py "$root"
python3 tests/test_games_arm.py "$root" "$work/tools/usr/include"
python3 tests/test_games_flow.py "$root" "$work/tools/usr/include"
python3 tests/test_games_flow.py "$root" "$work/tools/usr/include" --arm-launcher
for app in launcher menu; do
    python3 tests/test_$app.py qemu-arm -cpu arm926 "$root/bin/flip-$app"
done
python3 tests/test_storage.py "$img" "$root/bin/flip-storage" "$(command -v qemu-arm)" "$root" "$work/tools/usr/bin"
python3 tests/test_mtp_arm.py "$root"
bash tests/terminal.sh "$root" "$work/tools/usr/include"
```

[Music ARM procedure](KERNEL-REVIEW.md#reproduce-outside-the-checkout).
The host suite covers metadata validation, the v1.0.0 Gearboy save layout, isolated
firmware/display overrides, and edit/save/reset of SD profiles. ALSA tests use tests/alsa-null.conf.

**Direct QEMU** runs the restored ARM frontend and core four times with
SDL dummy and isolated ALSA null. A writes 0x42 into the probe's second
SRAM byte. The cold-start counter reads 0, 1, 1 after loading the automatic
state, then 0 for GBC. Two R1 presses must not quit; a later SDL quit event
ends the test. The centre-button menu still needs physical validation.

**Launcher flow** builds the real Flip Launcher and helper, with the
V90 device calls simulated, and runs the actual handoff and stock ARM
RetroArch. The optional ARM launcher mode also runs both UI/helper
binaries under QEMU. It verifies the PID survives the exec round-trip,
the USB lock is held during play, the selected ROM appears again
after exit/error, and the per-game display config does not overwrite the
global config. It also checks SRAM, savestate reload, core failure, zero-byte
recovery and a short write forced on the real frontend with a file size limit.
When updating RetroArch, verify that it still opens the session with `wb`,
writes sequentially and closes on the same thread. The preload uses `w+b`
for that stream so the readback cannot switch files. Host and ARM writer
tests cover buffered and unbuffered failures, reopening and truncation.
Physical screen, input, audio and power behavior still need a V90.

## Build experimental RetroArch and gpSP binaries from source

On x86-64 Linux, extract a reference Flip SYSTEM as above, then run:

```bash
./scripts/build-games-from-source.sh "$root" dist/games-from-source
```

The output directory must be new, and its parent must exist. The script
pins the Beta 2 RetroArch and gpSP revisions, their Miyoo patches, the
SDL/ALSA build headers and an ARM soft-float Bootlin SDK by SHA-256. It links the frontend against the extracted image's SDL, ALSA and
zlib (including SDL’s tslib dependency), and keeps their hashes in the
build report. It produces a frontend
and two gpSP binaries from clean trees with `platform=miyoo`. GCC and the
flags are the same in both core builds; only the 32 or 4 MiB ROM buffer
changes. Both disable PGO: the Beta 2 profile was generated for another
GCC version, so this is not a byte-for-byte reproduction of the release.

This command does not change `./build.sh`, install a core on DATA, flash a
card or change which binaries ship. Compare the rebuilt cores with the
same frontend, ROM, BIOS and settings. With Zig and static qemu-arm on
PATH, run `python3 tests/test_gpsp_build.py "$root" dist/games-from-source "$headers"`
using a directory with `libretro.h` from the pinned gpSP or Gearboy source.
The synthetic test checks reads from the final page of 16 and 32 MiB ROMs,
not hardware speed. Do not mix SRAM or savestates
between test variants. The normal image remains the hardware baseline.

## Comparing defaults on hardware

Use the same original V90, flashed image, ROM hash, regional video mode,
scene and volume for both launches. Start each run from the same in-game
point; don't share savestates across cores or BIOS modes. Test both a
representative game and a demanding scene (e.g. a Super FX title for SNES).
Report what runs acceptably; a synthetic pattern in QEMU is not a speed ranking.

- Record the actual clock with `cat /sys/kernel/flip_cpu_clock/rate` (Hz)
  on Flip, and the governor under `/sys/devices/system/cpu/cpu0/cpufreq/`
  when available. If no live reading is available, record the image/boot
  clock configuration and say the live clock is unverified. Keep the
  same CPU profile for core comparisons; vary it only for clock tests
  using Flip's supported per-core options.
- Keep ALSA, nearest resampling, no filters or smoothing, and disable
  rewind, run-ahead and thumbnails for the comparison. Record the core's
  reported pixel format and framebuffer bpp; 16-bpp output alone does not
  rule out a software conversion. The pinned RetroArch 1.16
  [nearest driver](https://github.com/libretro/RetroArch/blob/35e140ae0840b702a166ab5f1e35be32d065d6b5/libretro-common/audio/resampler/drivers/nearest_resampler.c)
  uses float; do not assume fixed-point from the driver name.
- The Beta 2 PicoDrive ELF contains Cyclone and DrZ80. PCSX reports
  `gpu=unai_old` and includes the ARM dynarec. The pinned
  [gpSP](https://github.com/libretro/gpsp/blob/092c5144827ee3ac07a6af9276244221c303ca41/libretro/libretro.c#L989-L1025)
  requests RGB565 and, in Auto BIOS mode, tries `gba_bios.bin` from the
  frontend's system directory before falling back to its built-in BIOS.
  Record whether Auto used user-supplied firmware or the built-in BIOS.
  Flip doesn't override that core option.
- Record FPS, audio gaps, exit status, peak `VmHWM`, current `VmRSS` and
  system `MemAvailable`. On failures, check kernel logs for OOM evidence
  rather than inferring it from a crash. Verify matching arcade ROM sets
  and required assets first. Verify that only the helper and emulator
  (not the Flip Launcher process) are present during play.
- Verify SRAM after a clean software shutdown. Evaluate periodic SRAM
  flushing separately per core; support and write behavior vary. Do not
  test by cutting power to a card with important data.

## Hardware gate for Iván and Mimitchi

1. On a spare original V90 card record the image SHA, kernel, clock,
   brightness and volume. Generate CC0 content with
   `python3 tests/gb_probe.py Probe.gb` and repeat for Probe.gbc.
   Use internal boot. Verify MTP blocks Games, then turn USB off.
2. Check both probes and one licensed scrolling game per model. Exercise
   D-pad, A/B, X/Y, Start, Select and both shoulders. Repeat centre →
   **Close Content** ten times; verify double R1 does not close the game.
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

## CPU frequency by core (original V90 family)

Flip leaves the boot clock unchanged by default. On the tested original
V90 it was 408 MHz, read in Terminal with
`cat /sys/kernel/flip_cpu_clock/rate` (the value is in Hz).

**GBA (gpSP):** Keep the default display mode and start with System. If
audio or gameplay stutters, try 600 MHz first; for more demanding scenes,
try 696 or 720 MHz if needed. In a physical test of Pokémon Emerald,
600 MHz substantially improved audio with occasional short gaps; 696 MHz
was nearly smooth and at 720 MHz no slowdown or gaps were observed.
See the [full frequency comparison and limitations](TESTING.md#gba-cpu-frequency-comparison).
Higher clocks trade potential battery life and stability for performance;
choose the lowest acceptable setting for your game. System remains the
default, and no display or audio quality changes are required to try a
different clock.

**Experimental PS1 on dev.27 (original V90):** Resident Evil 3: Nemesis ran
without an official BIOS using PCSX ReARMed's HLE fallback. At the system clock
it had sustained slowdown. A 600 MHz per-core setting made it noticeably
faster and closer to playable, but slowdowns remained. The improvement was
still observed after power cycling and relaunching the game. PS1 memory-card
save and reload were not tested in this run. The default stays
**System Default (core)**. The 600–720 MHz settings are optional experiments,
not a validated range for this game; 720 MHz was not tested in this run.
**Expect bugs and slowdowns.**

In **Games**, highlight any game or system and press **X**. Choose the
core, then **CPU**, and press **Start** to save. The MHz setting follows
the selected core, not the ROM or console: choosing 720 MHz for gpSP
also affects any other game that uses gpSP. Use **SYSTEM DEFAULT (CORE)**
to leave the system clock alone. Resetting the game options does not
reset the shared core clock.

`DATA/Config/Games.ini` stores the optional override separately:

```ini
[core:gpsp]
cpu_mhz=720
```

All **70** GMenu2X core links in MiyooCFW 2.0.0 Beta 2 MUSL leave the
link clock unspecified (including gpSP, mGBA and PCSX ReARMed). They
inherit the launcher default of **720 MHz**, not different per-core
values. See the [launcher default][miyoo-freq]. Flip offers that setting
as an experimental opt-in, not as a global or preselected overclock. Its
other choices are 528, 600, 648, 672 and 696 MHz. The community NxHope
image asks for 702 MHz for GBA and PS1; that menu value is not a measured
clock and is not an exact rate exposed by this PLL. A firmware default is
not proof that a given handheld is stable at that speed.

The root helper applies the override before launching the unprivileged
emulator, then restores the previous clock after exit, startup failure
or a game crash. The recovery launcher also attempts restoration if
the helper itself died. A small module uses Linux's
[Common Clock Framework][linux-ccf] and lets the Suniv CCU perform the
oscillator bypass and PLL relock. It does not change board voltage,
the boot clock, or expose `/dev/mem` to programs. Without the module
(for example, in the VM), **CPU: UNAVAILABLE** is expected and games
use the system clock without erasing any saved core setting. If a
supported board rejects an explicit request, return the core to
**SYSTEM DEFAULT (CORE)** to play without an override.

Measure the real clock, stability, battery and audio on a V90 before
recommending 720 MHz as a default. Simulated tests check profile
selection and restoration logic, not the physical PLL or FPS.

[miyoo-freq]: https://github.com/MiyooCFW/gmenu2x/blob/bb3d31600bcac91ee1ec19c10faba4f621ed3f38/src/platform/miyoo.h

[linux-ccf]: https://docs.kernel.org/driver-api/clk.html

### Reproducible Cloud GBA candidate

The [whole-tree follow-up](CLOUD-1.0-AUDIT.md#gba-candidate-and-remaining-acceptance)
built the existing recipe twice from clean directories and compared every
output hash. Both gpSP cache sizes passed the ARM926 16/32 MiB ROM-tail
regression. Stage the matching source submission separately:

```sh
scripts/games-sources.sh /new/games-gpsp-sources --gpsp
```

This emits `Games-gpsp-inputs.tar.gz`. The frontend tree has the five Miyoo
patches applied; gpSP is the original pinned tree and its Miyoo patch remains
in `recipes/package/libretro-gpsp/` for the build script to apply once. The
free Open GBA BIOS/source is upstream test material, not proprietary firmware.
Retain `BUILD-INFO.txt` and `SHA256SUMS` with the candidate. Verify/rebuild
against the exact SYSTEM dependency hashes; this source submission does not
complete the obligations of all other image components. No new core is
installed by the normal build, and the 4 MiB candidate remains experimental
until the consolidated physical session passes.

For current main, use [the compact candidate](BUILD.md#compact-10-test-candidate).
