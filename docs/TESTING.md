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
| Historical test build and provenance | [Tier 1 local image](TIER1-LOCAL.md) · [Tier 1 binary audit](TIER1-REDISTRIBUTION.md) · [Compact image inventory](#compact-test-image-component-inventory) |
| Platform and performance | [Cloud audit and hardening](CLOUD-1.0-AUDIT.md) · [Kernel experiment](KERNEL-REVIEW.md) |
| Interface | [Native UI](renders/native-ui.md) · [Launcher UI verification](renders/minui-validation.md) |

See the [dev31 test results and manifests](release-audit/dev31/README.md) for both private candidates.

The [full dev30 inventory](release-audit/dev30-full/README.md) records the
70-core artifact separately from the compact tests below.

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

- Host and ARM926 user-mode checks passed. FAT32 2/16/64 GB fixtures and
  legacy DATA preserved 5,243,007 bytes. Foreign layouts refused. Tested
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

## Physical V90 observations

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

The only compact image currently in `dist` is the prior private test image,
not an image built from current `main`.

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

### Exact binary inventory and disposition

| Image component | Version / origin | License and source material |
| --- | --- | --- |
| BOOT SPL, U-Boot, boot script and V90 DTB | MiyooCFW 2.0 beta 2 musl release, hardware files pinned by `scripts/build.py`; DTB is patched for the Flip brightness table | U-Boot/SPL and kernel source, exact configuration, patch set and build instructions must accompany the image. Existing repository links and checksums identify inputs but do not deliver all corresponding sources as a release set. |
| Linux 5.15.141 V90 kernel and modules | MiyooCFW kernel commit `437e6d57f136f50678c2327cc9d6200b44df9a28`; Flip applies its checked patches and configuration | GPL-2.0-only kernel sources, exact .config, patches, compiler, commands, module source and notices are required. Repository source/build material exists, but the release source bundle and reproducible offline rebuild have not been assembled and checked against these exact bytes. |
| BusyBox | Debian armel BusyBox package SHA is pinned in `scripts/build.py` | GPL-2.0-or-later; `licenses/BUSYBOX-COPYRIGHT.txt` is included in SYSTEM. The exact Debian source package, patches and relink procedure are not in the Games source archive. |
| musl runtime and compiler support files | MiyooCFW beta 2 userspace plus Debian armel compatibility libraries | musl notice is in `licenses/musl-COPYRIGHT.txt`. A full exact source/build/relink collection for inherited runtime and compatibility files is not staged with this image. |
| Flip Launcher, Menu, Explorer, Editor, Storage, Music and helper | Flip sources at image build revision; source files are under `src/` and scripts | Flip-owned code currently has no repository-wide license declaration. This is a maintainer decision. Keep this decision separate from third-party licenses. After choosing, add the license text and confirm contributor rights before stable publication. |
| Terminal `st-sdl` | Miyoo st-sdl revision and Flip patch are pinned in the build inputs | Upstream license and attribution, patched source and build recipe must ship. `docs/RETROARCH.md` does not cover it. |
| RetroArch 1.16.0 | MiyooCFW beta 2 binary in this test image | GPL-3.0-or-later. Existing notices are `licenses/RetroArch-GPL-3.0.txt`, `RetroArch-components.txt`, `RetroArch.md`. The current `dist/Games-gpsp-inputs.tar.gz` is not RetroArch's full corresponding source. |
| Gambatte and Gearboy | MiyooCFW beta 2 cores in this image | Gambatte GPL-2.0 text is in `licenses/Gambatte-COPYING.txt`; Gearboy GPL-3.0-or-later and bundled LGPL audio components are covered by source-level notices in `licenses/RetroArch.md`. The image's matching core hashes are in its binary manifest. The core sources are staged by `scripts/games-sources.sh`, but no verified image-wide source set accompanies this candidate. |
| gpSP 4 MiB | Source build of gpSP revision `092c5144827ee3ac07a6af9276244221c303ca41`, Miyoo Buildroot recipe and pinned Bootlin SDK | GPL-2.0. Its license and build report are inside the candidate SYSTEM. `dist/Games-gpsp-inputs.tar.gz` is a Games-only source archive with SHA `522800960d9516dd3a2ca1c88f4b504ebef288e773d4fced2adbc3c1d2c57b25`. It does not include full SYSTEM sources. |
| ALSA, mpg123, SDL, zlib, tslib, fonts and other libraries | Mixed Debian armel packages and MiyooCFW build files; see the image manifest for exact shipped paths/hashes | Notices exist for ALSA and DejaVu, but there is no complete package/version/license/source/relink map for all shipped shared libraries and the decoder. |
| Games metadata, core info and presets | MiyooCFW metadata and Flip configuration | Core-info MIT notice exists. GBA filter/presets and other configuration provenance need explicit attribution where sourced. |
| ROMs, commercial firmware and BIOS | No ROM or proprietary BIOS is included | The user supplies original ROMs and BIOS files when a core requires them. Flip's factory folders and documentation do not grant rights to such data. |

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
