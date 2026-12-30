# Flip checklist

This is the working backlog, not a release checklist. See [Testing](docs/TESTING.md)
for recorded results and [GitHub Releases](https://github.com/taichikuji/Flip/releases)
for published builds. Development prereleases support physical testing; open
hardware experiments are not blockers to publishing a test image.

## Apps and everyday use

- [x] Add [opt-in settings, playlists and reading positions](docs/LAUNCHER.md#remember-settings-between-launches) for the original GMU and Pixel Reader IPKs.
- [x] Verify [editable profiles](docs/LAUNCHER.md) for trusted shortcuts and folders,
  including reset, migration and fixed built-in paths and privileges.
- [ ] Try a legacy SDL game on the original V90 and check that Flip recovers
  its screen, controls and audio after a failed launch.

## Games

- [x] Confirm normal Boot to Game and in-game save/load on the original V90 with v1.0.0-dev1 (30 December 2026).
- [ ] Before the next stable release, validate the remaining [Boot to Game recovery](https://github.com/taichikuji/Flip/issues/3)
  scenarios on the original V90 with a backed-up spare card and stock clock
  - [ ] Alternate cold boots to Home and the same game on two cards. Record
    logo-to-frame time, audio, input and any failure log before rebooting.
  - [ ] Hold B once, release at Home, then reboot without B. Check a slow core,
    a missing ROM and a manual retry. Check the last-game target after an app.
  - [x] Confirm clock restoration on exit with a 720 MHz GBA profile (dev1,
    original V90, 30 December 2026). Serial checks also confirmed that
    RetroArch exited and available memory recovered.
  - [ ] Confirm save states and custom settings on exit.
    Verify MTP transfer, rescan, clean shutdown and a subsequent cold boot.
- [x] Verify the 68 core hashes, stage selected submodule notices and reproduce 4 MiB gpSP.
- [x] PicoDrive and Snes9x 2002 variants rebuilt and reviewed for v1.0.0,
  as confirmed by the maintainer. Preserve all [68 pinned core hashes](docs/UPSTREAM.md#availability-for-the-68-core-image)
  in Flip-only updates.
- [ ] Compare PS1 performance and saving with real content. It remains experimental.
- [ ] Evaluate standalone emulators individually if they offer a clear benefit.
- [x] Make long selected ROM and Explorer filenames easier to read without
  shrinking the list or animating every row ([MiyooCFW #579](https://github.com/TriForceX/MiyooCFW/issues/579)).
- [x] Tell users when the 4,096-ROM catalog limit is reached; keep the bound
  and leave all files untouched ([#672](https://github.com/TriForceX/MiyooCFW/issues/672)).
- [x] Compare existing lightweight scaling options in ARM926/QEMU and migrate
  factory presets without changing their appearance.
- [ ] Compare the presets on the physical V90; change defaults only if it
  preserves playable frame timing ([#546](https://github.com/TriForceX/MiyooCFW/issues/546)).
  - [x] GBA (Pokémon Emerald): normal gameplay and save/load tested on dev1.
  - [ ] GB/GBC, NES and SNES: check image, controls, audio and return to launcher.

## Hardware experiments

- [x] Bound shutdown waits and unify launcher preferences; verify brightness
  restoration and migration in host and QEMU tests.
- [x] On dev1, repeat immediate shutdown after gpSP and verify brightness and
  volume persistence after power cycling (original V90, 30 December 2026).
- [x] Verify USB Serial on dev1: macOS enumeration and interactive shell;
  read-only SquashFS, writable VFAT DATA and active 256 MiB swap confirmed.
- [ ] Check shutdown after a real MTP transfer; USB Serial passed, but MTP
  itself was not tested on dev1.
- [ ] Check USB Serial after returning from games and reconnecting the cable;
  see the [historical reproduction](docs/TESTING.md#regressions-and-measurements-identified-in-the-dev22dev23-tests).
- [x] Compare GBA CPU frequency settings on the original V90 and document
  the results without changing the factory frequency.

- [ ] On the original V90, time cold boot to Home and D-pad response with a
  large SD catalog. Check RGB565 output for tearing, focus after USB rescans,
  and peak launcher RAM during scans and game return.

- [ ] Measure battery life, sustained frame timing and audio on the V90 when useful.
  Verify the 5% brightness floor, battery readings while charging and unplugged,
  and the safe shutdown/physical switch sequence; never infer charging from voltage
  ([#574](https://github.com/TriForceX/MiyooCFW/issues/574), [#396](https://github.com/TriForceX/MiyooCFW/issues/396), [#244](https://github.com/TriForceX/MiyooCFW/issues/244)).
- [ ] Evaluate an explicit screen-off mode during paused games only if input
  ownership and reliable wake can be preserved; no kernel suspend requirement
  or unmeasured power-saving claims ([#642](https://github.com/TriForceX/MiyooCFW/issues/642)).
- [ ] Keep the [Linux 6.18 experiment](docs/KERNEL-REVIEW.md) separate from the
  current kernel. Record driver review and recovery evidence before changing defaults.
- [ ] Treat in-place updates as a separate experiment, not part of flashing a release.
