# Flip checklist

This is the working backlog, not a release checklist. See [Testing](docs/TESTING.md)
for recorded results and [GitHub Releases](https://github.com/taichikuji/Flip/releases)
for published builds.

## Apps and everyday use

- [ ] Add opt-in persistent settings, playlists and reading positions for imported apps.
- [ ] Finish editable launch profiles for trusted shortcuts and app folders.
  Keep shipped executable paths and privileges fixed; test reset and migration.
- [ ] Try a legacy SDL game on the original V90 and check that Flip recovers
  its screen, controls and audio after a failed launch.

## Games

- [ ] Record any remaining on-device auto-start edge cases: no launcher flash,
  a new last-played target, return to Home, a deleted ROM, and temporary
  mount or emulator failure. Native apps must not change the target.
- [ ] Compare PS1 performance and saving with real content. It remains experimental.
- [ ] Evaluate standalone emulators individually if they offer a clear benefit.
- [ ] Make long selected ROM and Explorer filenames easier to read without
  shrinking the list or animating every row ([MiyooCFW #579](https://github.com/TriForceX/MiyooCFW/issues/579)).
- [ ] Tell users when the 4,096-ROM catalog limit is reached; keep the bound
  and leave all files untouched ([#672](https://github.com/TriForceX/MiyooCFW/issues/672)).
- [ ] Compare existing lightweight scaling options on the V90; expose a
  smoother option only if it preserves playable frame timing ([#546](https://github.com/TriForceX/MiyooCFW/issues/546)).

## Hardware experiments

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
