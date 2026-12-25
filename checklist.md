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

## Hardware experiments

- [ ] On the original V90, time cold boot to Home and D-pad response with a
  large SD catalog. Check RGB565 output for tearing, focus after USB rescans,
  and peak launcher RAM during scans and game return.

- [ ] Measure battery life, sustained frame timing and audio on the V90 when useful.
- [ ] Keep the [Linux 6.18 experiment](docs/KERNEL-REVIEW.md) separate from the
  current kernel. Record driver review and recovery evidence before changing defaults.
- [ ] Treat in-place updates as a separate experiment, not part of flashing a release.
