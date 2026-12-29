# Testing Flip on the original V90

Use the [build guide](BUILD.md#linux-host-checks) for host regressions and
[the 32 MiB ARM926 VM guide](V90-VM.md) for boot, storage and launcher checks
without a handheld. The VM does not reproduce the V90 screen, audio,
physical USB or power behavior. Record the image under test when comparing
results.

## Evidence and experiments

| Topic | Reference |
| --- | --- |
| Storage, USB and boot | [Storage](STORAGE.md) · [USB and serial probe](USB.md#repeatable-serial-checks-for-10) · [Boot diagnostics](DIAGNOSTICS.md) |
| Games and core comparisons | [Core matrix](CORE-MATRIX.md) · [70-core Beta 2 comparison](BETA2.md) · [RetroArch A/B](RETROARCH-AB.md) · [Standalone emulator research](MIYOOCFW-EMULATORS.md) |
| Historical test build and provenance | [Tier 1 local image](TIER1-LOCAL.md) · [Tier 1 binary inventory](TIER1-REDISTRIBUTION.md) · [Compact image inventory](#compact-test-image-component-inventory) |
| Platform and performance | [Cloud audit and hardening](CLOUD-1.0-AUDIT.md) · [Kernel experiment](KERNEL-REVIEW.md) |
| Interface | [Native UI](renders/native-ui.md) · [Launcher UI verification](renders/minui-validation.md) |

Historical inventories cover [dev31](release-audit/dev31/README.md)
and [dev30](release-audit/dev30-full/README.md).

## Launcher stack and editor buffer

Compared the buffer change with `e8a408f` and the `v1.0.0` tag. The
16 KiB editor buffer now lives in Explorer. GCC `-Os -fstack-usage`
reported 19,040 → 2,672 bytes for `games_home_show` and 19,280 → 2,912
for `games_show`. The corresponding Zig 0.15.2 ARM926 prologues,
including saved registers, use 18,688 → 2,312 and 37,568 → 4,816 bytes.
Both older revisions had the larger frames. The Home,
Games, Options, Explorer and editor previews matched byte for byte.

With the same 4,096 cached paths and RGB565 fixture in
`tests/bench_home.py`, median host RSS over seven runs was 1,608 KiB
for both older revisions and 1,600 KiB after the change. All three drew
one frame and used zero additional CPU ticks in 10.5 seconds of idle.
The stripped ARM926 launcher, menu and Explorer shrank from 146,804 to
146,708, 107,124 to 107,052 and 105,772 to 105,548 bytes respectively.
QEMU 10.0.13 user mode (`-cpu arm926`) ran seven alternating samples
of each build with 4,096 synthetic ROM paths on tmpfs and an in-memory
RGB565 framebuffer. In order: v1.0.0, e8a408f, then the buffer change.
Median wall times for catalog load and first Home frame were 20.23,
28.13 and 21.72 ms. CPU time for 1,000 key events and draws was 303.86,
331.26 and 292.46 ms. Scanner wall time was 34.68, 32.26 and 38.07 ms.
The ranges overlap. The scanner uses the same code in the last two builds.
Host and ARM926 launcher, catalog, Explorer and simulated game return
checks passed. These runs do not measure V90 RAM or full-system boot.

## Opt-in IPK state

On the persistence change based on `e744a7e`, Zig 0.15.2 with the image
build flags produced a stripped ARM926 `flip-helper` of 32,932 bytes,
up from 27,444. The [IPK VM test](BUILD.md#original-ipk-smoke-test) ran
the original musl packages under QEMU 10.0.13, ARM926, 32 MiB. BusyBox
`time -v` measured each supervised session, including scripted key delays.
These are guest peak RSS figures, not total system memory or launch latency.

| Package | First boot | Second boot | Restored on the same VFAT card |
| --- | --- | --- | --- |
| GMU m1 | 8.95 s, 3040 KiB | 5.02 s, 3016 KiB | One playlist entry, preset file, volume 21 then 27 |
| Pixel Reader rev1.1 | 9.39 s, 4416 KiB | 5.23 s, 4436 KiB | Title bar off, reading address 0xdc then 0x1ce |

The test checked UID/GID 1002, no supplementary groups, denied DATA
writes, lock ownership during launch, refusal with the MTP marker set
and unchanged snapshot hashes after opting out. Physical MTP, SD power
loss, sound and controls remain hardware checks.

Paths relative to the temporary workspace were checked against
[GMU](https://github.com/Apaczer/gmu/tree/daa7ec6b87619491a218c4312f01debac8d046a6/src)
and [Reader](https://github.com/Apaczer/pixel-reader/tree/0355a86d1ae0a492c0a305240a2335b0faa86af3/src/reader).
GMU writes `.config/gmu/gmu.conf` and `.local/share/gmu/playlist.m3u`.
Its preset dialog targets `mnt/apps/gmu/`. The VM seeded `rock.m3u`
and checked restoration before exec. It did not navigate the preset dialog.
Reader writes `settings`, `activity` and `books/<32 hex digits>.address`
under `mnt/apps/reader/.pixel_reader_store/`. Caches stay temporary.

## Catalog and app profiles

Compared with `4fbfdcd`, stripped static ARM926 builds (Zig 0.15.2,
`-target arm-linux-musleabi -mcpu=arm926ej_s -Os -static -s`) grew from
146,076 to 146,804 bytes for Launcher and 105,172 to 105,772 for Explorer.
The selected label uses a bounded stack buffer with no animation timer.

The host suite passed. A separate host scan of 4,097 synthetic GB files
indexed 4,096 and preserved all 4,097 contents. Run the UI, games-catalog
and app-profile targets from `tests/host.sh` with the ARM flags above
in the [32 MiB VM](V90-VM.md) as root, using separate empty writable
directories for the last two. All three passed on ARM926 Linux 5.15.141,
including selected suffix pixels, cache sizes 4,095–4,097 and real
unprivileged shell launches with literal arguments. The VM used synthetic
files and a memory framebuffer. Physical readability remains untested.

### Repeated extensions during a catalog scan

Compared `3fd3155` and `77d5609` with the ARM flags above on the same
32 MiB ARM926 VM and VFAT volume. A temporary variant of
`tests/test_games_catalog.c` timed the worker from taking the DATA lock
through atomic cache replacement and unlock, excluding UI and reload.
Each build ran once to warm up, then the order alternated by pair.

| Synthetic files | Pairs | Before, median ms (range) | After, median ms (range) | Peak RSS including reload, both (KiB) |
| --- | ---: | ---: | ---: | ---: |
| 256 games each in gb, gbc, gba, nes and snes plus 1,280 JPGs in artwork | 7 | 2,625 (2,335–3,033) | 1,206 (967–1,273) | 920 |
| 4,096 GB games in gb | 5 | 2,030 (1,717–2,214) | 2,029 (1,802–2,224) | 984 |
| 1,024 files with alternating extensions at the root | 7 | 546 (498–1,042) | 530 (456–599) | 952 |

Cache hashes matched in every pair. Reusing the last classification saved
CPU time on runs of unsupported extensions (2,464 to 1,017 ms median for
the artwork case). Neither games alone nor alternating extensions showed a
clear speedup. Physical SD latency remains unmeasured.

## Display presets on ARM926

The [display guide](RETROARCH.md#choosing-a-display-mode) lists the output
sizes. Comparing `aa370c6` with `02c8861`, the static ARM launcher grew from
147,052 to 147,076 bytes. The LZ4 SYSTEM grew by 220 bytes before padding.
Both local test images used 85,200,896 bytes after padding and the same
68 core binaries. A host comparison of Gearboy and PCSX ReARMed across
six display choices, two BIOS choices and manual or automatic launch
matched arguments, config bytes, save markers and preloads in all 48 cases.

On QEMU 10.0.13 ARM926 with the pinned RetroArch 1.16, a test preload
captured the RGB565 surface at entry to `SDL_Flip` using SDL dummy and ALSA
null. Factory output matched byte for byte before and after the migration
at presentations 120, 144 and 300 for GB, GBC, GBA, NES, SNES, Mega Drive,
Master System, Game Gear and PC Engine. The original charts used 4×5
text, single-pixel stripes and circles drawn for square pixels or TV. The
original NES and SNES game used a moving ship and a TV-corrected planet.
No retail data or external BIOS was used. Gambatte matched the reference
at each override level, from Soft in the appended config through Native
in the core override, Fill in the content directory override and Point in
the game override.

Separate ARM user-mode runs used 360 frames without capture, rotating the
mode order five times. CPU time includes QEMU and startup. The table shows median
ms (min–max) for the same chart on each core.

| Core and input | Point | Soft | Fill | Mix |
| --- | ---: | ---: | ---: | ---: |
| Gambatte GB | 1244 (1130–1878) | 1319 (1173–2463) | 1556 (1185–2387) | — |
| gpSP GBA | 1579 (1304–1772) | 1582 (1264–1969) | 1775 (1067–1957) | 1679 (1368–2520) |
| FCEUmm NES | 2055 (1966–3754) | 2408 (2326–4295) | 2311 (2122–4207) | — |
| Snes9x 2002 | 1892 (1544–2942) | 2246 (1611–3042) | 1813 (1475–2650) | — |

Ranges overlap under variable host load. In a separate 32 MiB VM, one
240-frame run per mode using the [VM benchmark](V90-VM.md) with the
display preset appended gave gpSP peak RSS of 7,960 KiB with Point and
8,692 KiB with Mix. A separate vertical 224×288 MAME 2000 capture lost 48
rows in Native Pixels. With automatic states disabled as on Flip, PCSX
ReARMed still paged out 1,697 pages with Point and 1,441 with Fill on a 320×240
HLE test. These single runs cannot rank filters. Verify LCD readability,
motion, audio continuity and battery life on the handheld.

## Core source inputs

Against the v1.0.0 binary manifest, bundle preflight matched all 68 core
ELFs. Staging each input separately verified 68 pinned archives and 18
selected gitlinks with notices. All 51 stock index entries have package
makefiles in Buildroot `fc489c06`. Their binary hashes verify imports,
not independent rebuilds. The 14 Flip builds use the prepared source
trees. Rebuilding the 4 MiB gpSP target from `build-games-from-source.sh`
matched SHA-256 `b0235cc22d23420d7cdd496f2bda5a3d4a18bc0bca5aec0d12a04a25c0069f7d`.
The index rejected altered PicoDrive, Snes9x 2002 and Gearboy hashes.
[Two variant recipes remain unresolved](UPSTREAM.md#availability-for-the-68-core-image).

## Boot to Game on ARM926

Compared `5bf0d00` and `1e7caa6` using [the VM procedure](V90-VM.md#reproduce-boot-to-game).
Repacked compact images reused the same BOOT, kernel and pinned runtime
inputs. Recompiled the changed ARM programs with the image build flags.
The baseline ELF manifest matched the previous build. All 68 core hashes
matched v1.0.0. The final launcher and helper grew by 592 and 644 bytes,
and the boot-only SDL library is 2,368 bytes. SquashFS grew by one 4 KiB
block. The card image remains 137 MiB.

| QEMU 10.0.13, ARM926, 32 MiB | Baseline | Updated |
| --- | ---: | ---: |
| Cold Home, median host seconds (range) | 4.565 (3.921–4.839) | 4.076 (3.821–5.418) |
| Auto-start, 120 frames and return, median guest seconds | 6.86 | 6.10 |
| RetroArch sampled peak RSS, median KiB (range) | 7,052 (7,012–7,584) | 7,424 (7,124–7,572) |
| No display, guest seconds to launcher | 14.10 to Games | 14.15 to Home |
| Display held open without video | Still blocked at 23.62 s | Home at 13.86 s |
| Missing ROM | Preference deleted | Home, preference kept |

Three alternating runs per build for each median. Cold Home measures from
the QMP greeting to a screendump matching the prepared Home frame, polled
every 100 ms. Game tests measure guest uptime from `flip-home` to the
returning launcher command line, sampling `VmHWM` about every 250 ms.
Individual fault runs include setup and cleanup. The initial blocked run
was stopped at the observation limit. Timing and memory ranges overlap.
No speed or memory improvement can be inferred for hardware.

The [issue #3](https://github.com/taichikuji/Flip/issues/3) reproduction
injected a stalled child. Once the old supervisor found an open framebuffer,
it blocked in `waitpid` without checking video progress. This explains the
unbounded wait in the test. The original hardware trigger remains unknown.
The empty config fixed in `5bf0d00` and the VM's absent mixer are separate.

- Both images passed clean setup, two further boots, Explorer input, file
  persistence and clean halt. The final UART probe checked DATA and swap.
- Gearboy ran a synthetic GB program, wrote SRAM and a state, and completed
  a 900-frame session past the startup deadline. No swap traffic was seen
  in the game runs. The tests used dummy SDL and null ALSA. Holding B,
  absent playback nodes, invalid config paths and both stalls recovered.
  The empty config matched factory bytes after repair.
- Host and ARM handoff tests checked manual launch, crash, missing core,
  unreadable settings, delayed DATA availability and clock rollback.
  ROM, profile, history, toggle, config, SRAM and state bytes survived the
  failed launches. Host tests exercised PCM, USB and failed shutdown steps.
  ARM user mode verified a 5,243,007-byte MTP round trip and responder restart.
- All 68 cores loaded and reported libretro API 1 in ARM user mode. Verified
  68 selected archive digests and evidence files with
  `scripts/check-games-licenses.py --fetch` and retrieved all 18 selected gitlink revisions. Three lack an
  identified evidence file. See [source availability](UPSTREAM.md#availability-for-the-68-core-image)
  and the [physical checks](../checklist.md#games). Loading alone cannot
  establish game compatibility or redistribution rights.

### Boot recovery follow-up against `3e0175c`

An 18-second stall before the game script ran exceeded the test's 15-second
limit because the supervisor waited for exec before starting its timer.
The updated ARM926 helper returned to Home without invoking the script.
A mode-000 Games.ini previously selected the default core. The updated
launcher reported the failed profile read and skipped the launch. The
[launcher flow](../tests/test_games_flow.py) checked the original ROM,
profile, auto-start flag, history, config, SRAM and state bytes after faults.

The storage fixture ran with host sh and ARM BusyBox under QEMU user mode.
A delayed P4 mounted after one simulated wait. An absent P4 exhausted ten
waits and mismatched geometry failed immediately. Neither failure formatted
or mounted DATA. The stripped ARM launcher grew by 136 bytes and the helper
by 180 bytes with the same build flags. These injected failures do not
establish the cause of the original V90 hang. [Hardware checks](../checklist.md#games)
remain required before release.

## v1.0.0 compatibility after cleanup

Compared the [official manifest](release-audit/v1.0.0/Flip-v90-v1.0.0.img.binaries)
with a 68-core build based on `42f2370`. The build reused pinned inputs and
the matching kernel. Of 127 binary hashes, 124 matched, including all cores.
The stripped ARM launcher, menu and storage tool shrank by 1,200, 120 and
104 bytes respectively. The compact image remains 137 MiB.

Host regressions passed. QEMU ARM926 loaded all 68 cores and exercised
GB/GBC saves, states and launcher return. FAT32 fixtures at 2, 16 and
64 GB preserved a 5,243,007-byte file. Invalid labels were refused without
rewriting either header.

The 32 MiB guest initialized a fresh 512 MiB virtual card after confirmation,
activated P3 and retained an Explorer file across shutdowns. A separate copy
of a card initialized by v1.0.0 booted with the rebuilt SYSTEM and retained
the same file, Games.ini and Music profile. The final test image used the
release permissions for cached kernel modules. All 550 remaining SquashFS
entries matched the original modes and owners. No physical V90 was used.

## Launcher on ARM926, 25 December 2026

Compared `f7e853c` with `112edb7` on QEMU 10.0.13 VersatilePB, ARM926,
32 MiB, with Zig 0.15.2 static musl builds at `-Os`. A temporary initramfs
ran both launchers on the lab kernel. Each used a simulated 320×240 RGB565
framebuffer, pipe input and the production renderer. The cached Game Boy
catalog used one core, four nested folders and permuted filenames
(`i * 173 % count`). The USB lock kept the scanner out of the timings.

| ROMs | Launch to Home, ms | Key to frame, ms | Key p95, ms | Home RSS, KiB | Peak RSS, KiB |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 15.565 → 12.217 | 1.229 → 0.605 | 2.710 → 1.316 | 456 → 456 | 476 → 476 |
| 256 | 21.175 → 16.830 | 1.339 → 0.675 | 2.934 → 1.686 | 480 → 480 | 500 → 500 |
| 4096 | 171.910 → 79.837 | 1.278 → 0.635 | 2.567 → 1.238 | 876 → 876 | 896 → 896 |

Medians except p95. Three VM boots with alternating builds, discarding the
first of eight runs per build and size per boot. Each cell covers 21 launches
or 1,344 inputs (32 Down, 32 Up per run). Timing starts just before launcher
exec or event injection and ends after the framebuffer write. Frame checksums
matched across builds. RSS includes the simulated framebuffer. Peak is
`VmHWM` after navigation. Host load affects these timings.

The Linux host suite, ARM926 catalog and launcher handoff tests passed.
A rescan that inserted Game Boy Color previously moved focus off GBA.
Tests now cover that insertion and the positions of Apps and Settings as
the list changes. The host idle probe recorded zero extra frames and zero
CPU ticks over 10.5 seconds on both builds.

## Boot checkpoints on ARM926 QEMU

Compared the dev30 boot scripts (unchanged at `08f0d99`) with RAM logging.
Both used the same main launcher, prepared dev30 card copies in host RAM,
writethrough virtual SD and 32 MiB VersatilePB VM. Times are independent
medians in ms, six boots per version, alternating versions with three boots
per destination. The checkpoint row is already included in the common stages.

| Interval | dev30 scripts | RAM log |
| --- | ---: | ---: |
| flip-init after mounting proc → flip-swap | 625 | 165 |
| flip-swap → flip-data | 240 | 85 |
| flip-data → audio setup | 420 | 125 |
| Audio setup → flip-home | 65 | 60 |
| Common total to flip-home | 1355 | 440 |
| Six checkpoint calls combined | 1010 | 85 |
| flip-home → launcher frame | 137 | 135 |
| flip-home → game video | 4979 | 5180 |
| Init mark → launcher frame | 1497 | 608 |
| Init mark → game video | 6416 | 5600 |

Test copies sent guest uptime (10 ms resolution, no suspend) and monotonic
frame timestamps to the virtual UART. The launcher mark followed its first
framebuffer copy. Direct boot used gpSP with a synthetic GBA ROM and marked
the first successful nonuniform SDL flip on dummy video. No launcher frame
preceded it. The game stage itself showed no speedup.

For timing only, both arms treated the missing V90 panel module as loaded
and used dummy sound nodes. Mixer initialization failed on both. Without
those substitutions the VM saved the panel error on BOOT as expected.
On a successful path BOOT remained byte-identical. The compact card test
also verified confirmation, active swap and a DATA file across shutdowns.

On the V90, film logo disappearance to first visible frame for both paths
on the same prepared card with the same ROM. Compare several cold boots per
build. VM timings exclude the bootloader, kernel and physical display.

## 19 December 2026 — compact test profile

Starting point `5c73b66`. Image code through `5ea2c78`,
serial harness `df63ffa`. This is a private GB/GBC/GBA test profile. The
two-core default and 70-core development bundle remain available. No retail game or proprietary BIOS is included. This profile preserves
the kernel, clock policy and GB/GBC default core.

- [Build the candidate](BUILD.md#compact-10-test-candidate). This run used
  cached, checksum-verified inputs. After fixing the variable path in
  Music's mpg123 diagnostics, the build resumed from the compiled kernel.
  A second independent Music build matched the installed binary byte for byte.
  Only Music differed in the 62-entry binary manifest between the two runs.
  The three cores, stock frontend, game defaults, zImage and modules matched
  dev.28. All 300 SYSTEM inodes had UID:GID 0:0.
- These hashes identify this run, not every future build. Raw 137 MiB, XZ 8,870,564 bytes.

```text
13eaf15ab0268891eec03991247a3ce93481edac2a6674fd8980b045656ea25a  Flip-v90-candidate.img.xz
2b61dab5ced9b0301afc179726e0ed77d795689948544eac967f895ba2e41161  Flip-v90-candidate.img
522800960d9516dd3a2ca1c88f4b504ebef288e773d4fced2adbc3c1d2c57b25  Games-gpsp-inputs.tar.gz
```

### Automated evidence

```sh
./tests/host.sh
python3 tests/test_rootfs_image.py dist/Flip-v90-candidate.img
# Build the lab kernel once as described in BUILD.md
python3 tests/v90-vm/compact.py dist/Flip-v90-candidate.img.xz .vm-squashfs /tmp/v1-cycles
python3 tests/v90-vm/serial.py /tmp/v1-cycles/3.img .vm-squashfs
```

- Host and ARM926 user-mode checks passed. FAT32 2/16/64 GB fixtures
  preserved 5,243,007 bytes. Foreign layouts refused. Tested
  launcher and power menu, ARM game return, SRAM and states, MTP interlock,
  failure recovery, Terminal PTY as UID 1002, GMU and Pixel Reader draw/exit,
  missing SDL, and MTP packet upload/download after responder restart.
  Tested the player with ALSA null at 22.05/44.1/48 kHz including seek,
  pause, EOF and corrupt input. None of these exercise the physical cable
  or speaker.
- QEMU 10.0.13, 32 MiB Versatile PB with lab kernel. Normal init left P3
  blank and P4 absent before A, initialized both after confirmation, then
  enabled 262140 KiB swap on subsequent boots. Explorer created DATA/1
  on boot two. After clean shutdown and boot three its SHA-256 remained
  `181210f8f9c779c26da1d9b2075bde0127302ee0e3fca38c9a83f5b1dd8e5d3b`.
  The V90 panel module does not load on this board. A separate diagnostic
  boot bypassed init on a disposable copy to test the serial probe against
  BusyBox, first with swap missing, then active, including DATA checksum.
- Both gpSP builds passed 16/32 MiB ROM-tail checks. The installed 4 MiB
  core ran [synthetic motion](V90-VM.md#synthetic-motion-fixture) without
  a core override or BIOS. 600 requested frames, 602 SDL presentations,
  11,432 KiB peak RSS, 14,088 KiB minimum available, zero pages swapped
  and no OOM. One synthetic VM run cannot qualify real motion or audio.

## v1.0.0 release validation

On 2026-12-26 the maintainer tested dev35 (`57c3628`) on the original V90:

- Observed a substantially faster launcher startup after the boot logo.
- Played Pokémon Emerald with gpSP; saving, loading and persistence across
  a complete power cycle worked, as did game auto-start.
- USB Serial Console confirmed read-only SYSTEM, mounted DATA and active
  256 MiB swap. At rest: 19,828 KiB available, no swap used. During gameplay
  the sampled readings included 9,804 KiB available, RetroArch RSS of
  13,872–14,032 KiB, 256 KiB swap used and no further page swapping or
  logged OOM, I/O or FAT errors. Continuous serial sampling affected
  perceived performance; gameplay improved when sampling stopped.
- MTP on Linux: 64 KiB uploaded, downloaded byte-for-byte, and removed.

The v1.0.0 image preserves the tested dev35 BOOT and SYSTEM payload
except for `flip-storage`, compiled from `d6eb2a0` for the standard SWAP
label. All 68 core files, remaining regular files, symlinks and modes
match dev35. The repacked image passed the root filesystem and core hash
checks, compact/full swap fixtures, boot setup checks and XZ integrity. The final image itself has not been
separately booted on a physical device; no fresh FPS, battery life or
full hardware coverage is claimed.

## Physical V90 observations

### GBA CPU frequency comparison

On 2026-12-28 the maintainer tested Pokémon Emerald on the original V90
with gpSP. After boot, Terminal reported `408000000` Hz from
`/sys/kernel/flip_cpu_clock/rate` with the system clock selected. The
test compared the supported per-core CPU settings by listening to music
during gameplay, including a demanding cave with a fog effect, entering
battles and saving in-game. The same handheld and game were used; the
exact installed image hash and the live rate during each game were not
recorded.

| CPU setting (MHz) | Gameplay and audio | In-game save |
| --- | --- | --- |
| System (408 measured) | Frequent audible interruptions, including while stationary | Not separately recorded |
| 528 | Noticeably better, but still interrupted in the cave | Slow |
| 600 | Near full speed by ear; very short gaps roughly every five seconds in the cave | Still slowed |
| 648 | Little change in gameplay versus 600 | Faster, still slowed |
| 672 | Some new gaps on entering battle; not consistently better | Nearly smooth |
| 696 | Practically smooth in the tested scenes | Slight slowdown |
| 720 | No slowdown or audio gaps noticed in the tested scenes | No slowdown noticed |

These are subjective observations from short runs, not measured FPS,
audio-gap durations, battery runtime or a sustained stability test.
Encounter transitions differ, and the save slowdown can also involve
storage I/O. Results cannot be generalized to all GBA games or handhelds.

For this turn-based game, 600 MHz is a reasonable starting point when
occasional gaps are acceptable; 696–720 MHz is worth trying when smooth
play is more important. Higher clocks can increase power use and heat
and reduce stability. No battery-runtime improvement or hardware lifespan
was measured. For action or racing games, test the most demanding scene
and pick the lowest clock that feels responsive. The default remains
System; see [how to choose a per-core clock](RETROARCH.md#cpu-frequency-by-core-original-v90-family).

### Physical smoke checks already confirmed

Maintainer observations on development builds, 2026-12-18. These are smoke checks, not a sign-off for the exact release candidate.

- [x] Play Pokémon Emerald on the original V90. Gameplay was noticeably better, with occasional slowdowns.
- [x] Save an in-game Pokémon Emerald save on the original V90. Save worked; persistence across a full power cycle was not separately recorded in this check.
- [x] Play music in Flip Music on the original V90. Basic playback worked.
- [x] Transfer a file over USB/MTP and verify it remains intact after shutdown
  and restart on the original V90.
- [x] Exercise Explorer's file editing on the original V90.
- [x] Run a command as non-root in Terminal on the original V90. Verify
  Shift, Backspace, Enter, and return of the screen and controls after exit.
- [x] Verify, in order, the LCD, keypad, palette persistence, playback with the
  backlight off, and the power switch sequence on the original V90.
- [x] Boot the compact dev.28 image on the original V90 with P3 swap active
  (262,140 KiB usable) and P4 DATA mounted at 14.4 GiB.

## Verification of the first hardening patch

- The MTP-resume regression failed on the original code with a stale catalog,
  then passed on host and ARM926. A clean resume still reuses its cache.
- Stock ARM RetroArch quit before the final test event with the old R1
  configuration. With the new default, all four launches survived both R1
  presses, flushed SRAM, and preserved the tested state reload. Host and
  ARM926 launcher/helper handoff regressions passed separately.
- The host suite and a complete standard image build passed. Image
  SHA-256: `53cdfbe06f8bf213a4904463ce120f6aa802bd57b54c10487852bd77208dfa13`.
  This remains a GB/GBC development image; no new public core is packaged,
  and no new hardware, timing or battery results are claimed.

## V90 hardware validation: dev22 and dev23

Tested on the original Powkiddy V90 on 2026-12-17. These are hardware
observations, separate from the [32 MiB QEMU lab](V90-VM.md). The retail
cartridge dump was supplied privately and is not included here.

### Boot and memory

| Build | SYSTEM | MemTotal | MemAvailable before launching | Slab | Swap |
| --- | --- | ---: | ---: | ---: | ---: |
| dev22 | Btrfs, read-only | 26,784 KiB | 13,924 KiB | 7,332 KiB | 0 |
| dev23 (`f82ea68`) | SquashFS LZ4, read-only | 28,024 KiB | 19,780 KiB | 2,568 KiB | 0 |

Confirmed `rootfstype=squashfs` in the boot arguments and SquashFS as the
actual mounted root. DATA remained VFAT on partition 3. Available memory
increased by 5,856 KiB on this device. These are point samples, not a RAM
guarantee under every workload.

### GBA: Pokémon Emerald, uncompressed 16 MiB

- **dev22, stock gpSP:** Linux killed RetroArch for OOM at 15,056 KiB of
  anonymous RSS, before playable video.
- **dev23, stock gpSP:** one attempt left a black, illuminated screen and
  an unresponsive serial shell. The forced restart lost that boot's
  in-memory log, so its exact failure is unknown. On the next boot the
  launcher recovered with a generic error; the kernel logged two OOM kills
  at 18,492 and 18,696 KiB anonymous RSS. The test copy matched the source.
- **dev23, temporary 4 MiB gpSP:** same ROM and no swap; reached Game Freak,
  the title screen, and a new game. RetroArch ran as UID 1002 with no
  launcher process left in memory. Sampled maximum RSS 12,944 KiB, with
  8,600 KiB of anonymous RSS and 10,352 KiB available at that sample.
  The core was staged under `/run` and bind-mounted for testing only.
  It is gpSP `092c5144827ee3ac07a6af9276244221c303ca41` from the 4 MiB
  experiment, built with a different toolchain than the stock binary.
  This is a working candidate, not an isolated cache-size benchmark.
- **Clean app exit:** the launcher reopened on the same ROM with status 0;
  no new OOM. The isolated test slot had a 128 KiB SRAM file and an
  automatic state. Reopening with auto-load temporarily enabled restored
  the professor intro. Saving from the game's menu in Littleroot Town
  (Villa Raíz), then relaunching with auto-load disabled, exposed the
  correct player and play time in **Continue** and loaded the saved town.
- **Performance is not a pass:** RetroArch displayed around 58–60 FPS in
  some intro screens, around 49 FPS in town, and the tester saw a drop
  to 46 FPS and heard slowdowns. These are short samples, not a sustained
  frame-rate or audio-underrun result. One additional window with no\n  controlled movement route and no intermediate captures produced 1,440\n  frames in 24.20 s (59.5 FPS mean). It cannot characterize movement\n  dips, frame pacing, or audio underruns.

### GBA correctness checks on the physical V90

Ran ARM, THUMB and Memory from the [same jsmolka test revision](V90-VM.md#gba-correctness-regression-reference)
with the stock dev23 gpSP. A temporary runner limited each launch to 120
frames and captured its result before quitting. ARM and THUMB reported
**first failure 225**; Memory reported **all tests passed**. All three
matched the ARM926 user-mode baseline. After the runs, the original game
runner and core hashes were verified with no temporary mounts remaining.
No `unsafe/` ROM was run.

### Open regressions and next measurements

- USB serial went silent after RetroArch exited, even with no key press:
  launch the ARM or Memory test with the 120-frame limit, watch Flip return
  to Games, then try a command on the still-enumerated CDC ACM port. The
  same symptom occurred after the R1 shortcut, so it is not specific to R1.
  Re-selecting USB Serial restored access without rebooting. On the V90,
  the serial shell's parent was the resumed Flip Launcher. Linux retains
  the helper's child-subreaper flag across exec, so it could adopt the
  serial shell and kill it as a leftover game process on the next exit.
  The helper now clears that flag before re-executing the launcher.
  The real exec/return regression failed on the old code and passed on
  host and ARM926 with the fix. Physical fix validation is still pending:
  three consecutive exits and a cable reconnect without re-enabling Serial.
- The forced cut set the FAT unclean-unmount flag. This is not proof of
  file corruption. Check DATA offline before a large write; do not repair
  a mounted filesystem.
- PS1 on hardware is not yet validated. The earlier QEMU Celeste Classic
  test passed without swap when exit auto-state was disabled, but this
  does not establish Resident Evil 3 behavior, SD contention, or physical
  audio. On hardware, compare gameplay and exit separately, with actual
  frame pacing/underflows and save/reload as separate checks.
- No FPS target was certified for GBA. Compare reproducible cache sizes
  and core options with identical source/toolchain and the same scene.
  Do not promote a build on boot or peak RSS alone.

### Reproduce the next hardware comparison

1. Use the same V90, microSD, ROM, BIOS mode and copy of the test save.
   Record the exact frontend/core build, swap state, and CPU clock if
   the kernel exposes it. Leave production config and normal saves intact.
2. Run a fixed scene at rest, then the same repeatable walking/running
   route in the overworld. Repeat each case. Keep ALSA enabled; do not
   capture whole screenshots or print per-frame logs over serial.
3. Read the RetroArch frame counter and `/proc/uptime` at each endpoint.
   The difference gives mean FPS. Log short windows or frame timestamps
   separately to detect dips and report audible slowdown or measured
   ALSA underruns separately. Do not equate FPS with audio stability.
4. Sample `VmHWM`, `RssAnon`, `MemAvailable` and the OOM log.
   Check menu return and SRAM reload separately from gameplay.

## Compact test image: component inventory

### Archived test artifact

This inventory describes a private test image built before v1.0.0.

- Raw image SHA-256: `104fcaec3887608a52f4a4224178e69b00179f86e7c45024a768238a6efbd774`
- Compressed image SHA-256: `13eaf15ab0268891eec03991247a3ce93481edac2a6674fd8980b045656ea25a`
- Raw size: 143,654,912 bytes. XZ size: 8,870,564 bytes.
- The image binary manifest has 62 entries. SYSTEM has 58 entries and BOOT
  has four entries including the pre-BOOT gap.
- This image predates the launcher history cleanup on current main
  (`d8509dd`). It is useful for inventory and earlier QEMU evidence, but
  it is not the v1 release image. Do not flash or approve it as the final
  candidate.
- Its XZ checksum is recorded in `dist/Flip-v90-candidate.img.xz.sha256`.
  The complete per-file inventory and hashes are
  `dist/Flip-v90-candidate.img.binaries`.

### Component provenance

See the [upstream source references and notices](UPSTREAM.md), the
[core inventory](../licenses/Beta2.md), and the build-specific binary
manifest above. These identify the inputs and notices for the recorded
image; source archives and hashes are not interchangeable with the
original binaries.

### Build provenance

`./build.sh --candidate` used the pinned MiyooCFW Beta 2 image. The earlier
local run reused cached inputs. The Games archive covers only Games inputs.

### Tests already evidenced

The earlier compact image passed host checks, ARM926/QEMU first boot,
confirmation before P3 setup, second boot with active swap, clean shutdown
and DATA persistence. Earlier ARM926 tests cover FAT fixtures, storage
refusal, launcher flows, Games core loading, synthetic ROM-tail checks,
MTP protocol, Terminal PTY and two original IPK smoke tests. Those results
apply only where the corresponding bytes are unchanged. They do not test
the exact current-main release image.

### New PicoDrive and Snes9x 2002 source variants

Two independent clean ARMv5 GCC 13.3.0 builds matched the new binaries:

| Core | SHA-256 | Bytes |
| --- | --- | ---: |
| PicoDrive (Cyclone + CZ80) | `98ffd8a65a298183689fba49c2c7e995873a121d5ae2638d848bd59f04e85533` | 1,889,812 |
| Snes9x 2002 Plain | `9009bda0e3889a14cf4fac3c132404a4c9ffd5bcad16598b613834cd406284e1` | 746,660 |

These hashes differ from the historical v1.0.0 variants. In QEMU ARM926
user mode with the v1.0.0 target libc, all 68 cores loaded and both new
cores ran 120 synthetic frames with audio callbacks. The SNES plain-cart
fixture ran; the DSP cartridge fixture was rejected. Real hardware and
sustained performance remain unverified. No claim is made about exact
correspondence of the old variants. The full host suite passed (110 PASS,
plus PCM playback); the packaged root filesystem has the same 68-core
inventory and passes the image metadata/manifest checks. The real ARM
RetroArch ran four sessions, preserving SRAM and a saved state. The image
was assembled from the checksum-verified v1.0.0 immutable BOOT and
unchanged ELF files, recompiling all changed Flip programs and the two
source variants; this is not a full independent kernel/bundle rebuild.
