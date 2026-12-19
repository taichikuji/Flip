# Flip 1.0 release gates: original Powkiddy V90

Original audit baseline: `1cc5899764ec95279ee02c817a7ccd4fd4958f3a`.
[Whole-tree Cloud audit, measured fixes and remaining gates](CLOUD-1.0-AUDIT.md). Flip is a single-user ARM926 system on a
32 MiB handheld. A passing build or VM is necessary, not proof of playability.
Keep one normal launcher and keep the independent recovery screen. Tag a
release candidate only when the image and its corresponding sources are ready,
then use one consolidated hardware session rather than a new dev per change.

## 19 December 2026 — ready for hardware qualification

**Hold stable.** Starting point `5c73b66`. Image code through `5ea2c78`,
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
- Test the **same file** on a spare card. These hashes identify this run,
  not every future build. Raw 137 MiB, XZ 8,870,564 bytes.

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

### What remains on this exact card

| Method | Required evidence |
| --- | --- |
| Human on original V90 | Observe a cold first boot, legible welcome before pressing A, progress, safe switch-off prompt and next Home. Test the D-pad, centre and shoulders, LCD brightness, screen-off Music with lid closed, headphones, speaker buzz and gaps, seek, track change, recovery and power switch. Repeat the Games route and save checks below. |
| USB serial after Home | Follow [the probe commands](USB.md#repeatable-serial-checks-for-10). Capture idle, play, Music and post-exit samples. Check clock, RAM, swap deltas, errors and process cleanup. Confirm it still responds after three exits and a cable reconnect. A human must enable serial, operate the console and reconnect the cable. |
| MTP client plus physical USB | Transfer 8 MiB both ways, check DATA only, Explorer exclusion, Games refresh and SHA-256 again after a cold boot. A host client can automate the transfers. Serial is unavailable during MTP. |
| Instrumented hardware | Record frame-time tails and audio underruns with target tracing. Compare battery life at fixed brightness and volume with USB disconnected. A voltage snapshot cannot measure endurance. |
| Maintainer | Review matching sources, notices, build/relink instructions and rights for all shipped components, including inherited boot files and SYSTEM. The Games archive covers only Games inputs. Document Flip's own licensing and supported scope before publication. |

## Must fix or verify before tagging

1. **GBA works in the dev.27 prerelease via gpSP.** Pokémon Emerald gameplay
   and saving were confirmed on an original V90 during development. The
   default source-build core list is still [Gambatte and Gearboy](../scripts/standard-cores.txt);
   that list does not describe the dev.27 prerelease. Keep the Gambatte
   default and Gearboy save path. For 1.0, qualify the exact pinned,
   source-built gpSP chosen for the release image. Earlier gameplay checks
   do not certify every game or the final image.
2. **Do not ship the experimental image or a source-incomplete release.**
   Verify the public image manifest, notices and matching source/materials
   according to [the distribution checklist](../licenses/RetroArch.md).
   Reuse [Flip's existing source build recipe](RETROARCH.md#build-experimental-retroarch-and-gpsp-binaries-from-source);
   make the exact recipe reproducible before promoting new binaries.
   No user ROMs or proprietary BIOS. No root license declaration was found at
   the reviewed revision; the maintainer must choose/document a license for
   Flip-owned code before importing a foreign launcher. Keep PS1 and
   unverified cores experimental rather than labeling them supported.
3. **Prove the first-boot, save and shutdown lifecycle on the image people
   can actually use.** Verify P1 BOOT, P2 SYSTEM, P3 256 MiB swap, P4 DATA.
   Verify that ambiguous DATA layouts are refused without formatting. The 256 MiB reserve stays on; measure swap I/O under play,
   not another swap-on/off experiment. The ordinary workload should avoid
   sustained paging. Do not promise an in-place upgrade.

## What to take from other V90 projects

| Reference | Adopt or test | Leave out |
| --- | --- | --- |
| [MiyooCFW 2.0 Beta 2](https://github.com/TriForceX/MiyooCFW/releases/tag/2.0.0-beta-2) | Its matched boot chain and [per-package gpSP build recipe](https://github.com/MiyooCFW/buildroot/blob/fc489c06805c6e818c30a2e19664a2a6246d7f3e/package/libretro-gpsp/libretro-gpsp.mk) are references. Compare actual play with the same measured MHz, ROM, BIOS mode and SD. | The entire core pack, settings as if they were measured Flip defaults, and unverified overclock or voltage changes. |
| [GMenu2X at the Beta 2 reference](https://github.com/MiyooCFW/gmenu2x/blob/bb3d31600bcac91ee1ec19c10faba4f621ed3f38/src/platform/miyoo.h#L198-L206) | Shortcuts and explicit launch settings; measure the attained clock. | Its implicit 720 MHz as a Flip default or any new clock below tested values. |
| [SimpleMenu 10.3 for Miyoo](https://github.com/fgl82/simplemenu/releases/tag/10.3) | Quick systems/favorites navigation and readable launch definitions. Compare the same catalog and actual memory before considering a replacement. | A second resident launcher, wholesale dependency port, or upstream artwork. [Code and artwork have different licenses](https://github.com/fgl82/simplemenu/blob/57833c1310c70d6c50ebac1807bd9e9226c80634/README.md). |
| [Jahed’s V90 setup](https://github.com/jahed/powkiddy-v90/tree/4ca396754698adba6079b005ebc8627e30e81bd4) | Clear loading/saving feedback and explicit safe shutdown are useful patterns. | Booting straight into RetroArch or enabling automatic state resume without testing native apps and SRAM. |
| NxHope stock | Useful cross-check for the hardware clock, dedicated swap, and standalone gpSP/PCSX behavior. Use the already inspected community backup as an empirical reference, not a source distribution. | Bundled proprietary content, unknown binaries and undocumented settings. |

**Keep Flip Launcher.** The standard launcher uses framebuffer + evdev. The
tools binary is for settings/recovery; it is not a second Games frontend.
SimpleMenu's [Miyoo build](https://github.com/fgl82/simplemenu/blob/57833c1310c70d6c50ebac1807bd9e9226c80634/simplemenu/Makefile#L9-L16)
links SDL 1.2, SDL_image and SDL_ttf plus image/font libraries. The release
asset is a static ARMv5TE executable. Here is the GNU `size` comparison of
the executable sections, in bytes (unstripped debug info isn't counted):

| ARM binary | Text | Data | BSS |
| --- | ---: | ---: | ---: |
| Flip Launcher, Zig 0.15.2 `arm926ej_s -Os` | 132,432 | 240 | 88,656 |
| SimpleMenu 10.3, official Miyoo asset | 1,935,805 | 4,288 | 4,784,312 |

The SimpleMenu ZIP SHA-256 is
`9bd10877340f33c1d2a7d27df0d8abace16781269769d0a276bc4b13b26c7b5d`.
Its static `favorites` array alone occupies 3,416,000 bytes of BSS
(`nm -S`); uninitialized pages need not be resident. This is not a
runtime comparison. Flip allocates its catalog dynamically, so compare PSS
and latency with equivalent catalogs on the V90. Don't remove SDL from
the image while Terminal, RetroArch and compatible IPKs need it.

**Native-app catalog residency follow-up.** The
[Cloud audit](CLOUD-1.0-AUDIT.md#verification-and-separate-sizememory-results)
measured and removed the cached ROM paths/table during Apps execution.
Games reopens the existing index on re-entry, preserving selection and
pending rescans. The measurements below describe the earlier baseline.

**Measure before restructuring the bundled apps.** Games already replaces
the launcher with a helper. Music, Explorer and Terminal return through the
waiting launcher and may leave an already-loaded ROM index in RAM. Record
PSS (proportional share of RAM), MemAvailable, launch/return latency and swap
page counters with empty and full catalogs, then release or defer the index
only if the measured cost matters. In a native Linux fixture stopping the
real launcher at its first Home render, 4,096 cached paths added 228 KiB of
anonymous PSS for short names and 356 KiB for four nested folders (medians
of seven fresh processes against an empty cache). This measures the
index cost on the host allocator, not V90 app footprint or latency. Music already decodes locally with
fixed-point mpg123 and uses bounded playlists; test large albums, headphones,
backlight off and closed lid before replacing it. Explorer pages directory
entries and has its own unprivileged boundary; preserve both. Measure a
directory at and beyond its limit instead of raising buffers speculatively.

## One hardware session for the release candidate

Record candidate SHA, image SHA-256, card, game hashes locally, exact clock,
core and BIOS mode. Use the [VM suite](V90-VM.md) first for catalog, storage,
save fixtures and bad-input regressions. Use the physical V90 for timing,
audio, input, USB and power. Test a fresh spare card, not the only copy of DATA.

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

### Remaining release-candidate checks

- [ ] **Boot/storage/USB:** first boot and subsequent boot; DATA persists
  across clean shutdown; MTP copy then Games refresh; serial still answers
  after three game exits and a cable reconnect; verify wrong or ambiguous
  geometry is refused. Record RAM and swap before a launch and at steady state.
- [ ] **Games:** GB/GBC and, to validate the 1.0 GBA build, Emerald on a fixed town
  walking/running route and a separate large ROM (32 MiB). Use identical
  scenes and test copies of saves. Run idle and motion, repeat the chosen
  candidate, and record frame-time tails, ALSA underruns or audible gaps,
  peak memory, swap I/O and OOM log. GBA's native cadence is about
  59.73 Hz; an intro average does not pass motion. Verify 3:2 GBA rendering,
  double R1 as gameplay, centre → Close Content, SRAM and manual state reload.
  A crash, repeatable audio stutter during otherwise ordinary motion, or
  save loss is a blocker. Actual gameplay performance is not inferred from QEMU.
- [ ] **Music/Explorer/Terminal:** local MP3, volume, seek, track change,
  wired headphones and screen-off/closed-lid behavior; long directory
  browse and safe copy/rename; a non-root Terminal command. Verify a return
  to usable Home and shutdown without a hard cut. Record idle and screen-off
  battery behavior under the same test conditions.
- [ ] **Publish:** verify the final image/source pair and checksum, and list
  what is supported. Anything that still fails or wasn't measured stays
  experimental; don't call the current development image 1.0.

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
