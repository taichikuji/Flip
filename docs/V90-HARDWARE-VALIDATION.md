# V90 hardware validation: dev22 and dev23

Tested on the original Powkiddy V90 on 2026-12-17. These are hardware
observations, separate from the [32 MiB QEMU lab](V90-VM.md). The retail
cartridge dump was supplied privately and is not included here.

## Boot and memory

| Build | SYSTEM | MemTotal | MemAvailable before launching | Slab | Swap |
| --- | --- | ---: | ---: | ---: | ---: |
| dev22 | Btrfs, read-only | 26,784 KiB | 13,924 KiB | 7,332 KiB | 0 |
| dev23 (`f82ea68`) | SquashFS LZ4, read-only | 28,024 KiB | 19,780 KiB | 2,568 KiB | 0 |

Confirmed `rootfstype=squashfs` in the boot arguments and SquashFS as the
actual mounted root. DATA remained VFAT on partition 3. Available memory
increased by 5,856 KiB on this device. These are point samples, not a RAM
guarantee under every workload.

## GBA: Pokémon Emerald, uncompressed 16 MiB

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

## GBA correctness checks on the physical V90

Ran ARM, THUMB and Memory from the [same jsmolka test revision](V90-VM.md#gba-correctness-regression-reference)
with the stock dev23 gpSP. A temporary runner limited each launch to 120
frames and captured its result before quitting. ARM and THUMB reported
**first failure 225**; Memory reported **all tests passed**. All three
matched the ARM926 user-mode baseline. After the runs, the original game
runner and core hashes were verified with no temporary mounts remaining.
No `unsafe/` ROM was run.

## Open regressions and next measurements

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

## Reproduce the next hardware comparison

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
