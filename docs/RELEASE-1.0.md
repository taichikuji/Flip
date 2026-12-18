# Flip 1.0 release gates: original Powkiddy V90

Baseline reviewed: `1cc5899764ec95279ee02c817a7ccd4fd4958f3a`.
[Whole-tree Cloud audit, measured fixes and remaining gates](CLOUD-1.0-AUDIT.md). Flip is a single-user ARM926 system on a
32 MiB handheld. A passing build or VM is necessary, not proof of playability.
Keep one normal launcher and keep the independent recovery screen. Tag a
release candidate only when the image and its corresponding sources are ready,
then use one consolidated hardware session rather than a new dev per change.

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
