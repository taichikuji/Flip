# Flip V90 review

Base: `main` matched dev16 (`a01b9d27a0b37c2d5eb0776f649b8c76d4bbc6ac`).
Design references only. All changes are original Flip code. No upstream
code, artwork or dependencies were imported.

## 1. Flip Launcher

- [x] Added L1/R1 jumps by displayed initial. [SimpleMenu groups digits and
  reads aliases](https://github.com/taichikuji/simplemenu/blob/29b02a7edcc46be420e34712249a3ab4eb97e914/simplemenu/src/logic/control.c#L305-L357)
  and [GMenu2X skips runs of matching initials](https://github.com/MiyooCFW/gmenu2x/blob/f11610ab4056793686aa6a20d5c5c58a43844410/src/browsedialog.cpp#L176-L188).
  Flip had only row and page movement. Walk the existing bounded list in
  [launcher.c](src/launcher.c), keeping Music and favorites distinct.
- [x] Kept [page navigation and position feedback](https://github.com/MiyooCFW/gmenu2x/blob/f11610ab4056793686aa6a20d5c5c58a43844410/src/browsedialog.cpp#L150-L175).
  Flip already preserves the row, clamps short pages and shows position
  and total. No extra scrollbar needed for 33 entries.
- [x] Kept [app-specific manuals](https://github.com/MiyooCFW/gmenu2x/blob/f11610ab4056793686aa6a20d5c5c58a43844410/src/linkapp.cpp#L131-L150).
  [apps.c](src/apps.c) already reads sidecar or bundle help and falls back
  to a description. The built-in Music guide needs no SD file.
- [x] Improved [text scrolling](https://github.com/MiyooCFW/gmenu2x/blob/f11610ab4056793686aa6a20d5c5c58a43844410/src/textdialog.cpp#L119-L154).
  Help clipped wrapped lines and output discarded earlier lines from view.
  Replaced the seven-newline shortcut in [screen.c](src/screen.c) with
  shared wrapping and scroll bounds. Output opens at the latest line.
  The existing 383-byte capture limit stays in place.

## 2. System review

- [x] Traced the pinned inputs through SPL/U-Boot, DTB, the patched Linux
  build and modules, Btrfs, BusyBox init, storage setup, audio initialization,
  Home and recovery. Kept the boot chain, partition guards, noexec mount,
  shutdown order and separate launcher, tools and Music processes.
- [x] Replaced the shared 32-bit composition buffer with byte indices and
  converted the palette once per frame. The theme picker has dedicated swatch
  slots. With Zig 0.15.2 ARM926 `-Os`, GNU `size` on flip-launcher before
  and after [25362cf](https://github.com/taichikuji/Flip/commit/25362cf27301d63f49a29888b3fddcbfa268737d) reported BSS 309,416 → 79,016 bytes and initialized
  data 176 → 240. This measures static sections, not device RSS or frame rate.
- [x] Music uses existing album traversal on Left/Right in Library. Show
  the selected folder and clear stale errors when browsing. Playback keeps
  track controls, remapping and screen-off operation.
- [x] Removed unconditional per-entry stat calls from the Music scan.
  FAT supplies the type in [dir_emit](https://github.com/MiyooCFW/kernel/blob/437e6d57f136f50678c2327cc9d6200b44df9a28/fs/fat/dir.c#L677-L678).
  Keep the unknown-type fallback and player_open checks. Stop at 256 tracks.
  QEMU ARM926 `-strace` on one album with 256 MP3 names and 100 text files
  showed 359 → 2 statx calls against dev16, with 256 tracks in both runs.
  No SD latency or battery improvement inferred.
- [x] The temporary USB test volume was superseded by SD-backed File Transfer
  in db5b338. Use an MTP client or a card reader for DATA.
- [x] Removed stale dev15 identifiers from the default image name, console
  and os-release after checking references. Development builds use
  `Flip-v90-dev.img` and `VERSION_ID=dev`. Updated kernel and shutdown docs.
- [x] Added the missing m4 preflight and centralized image permissions.
  Under umask 077 the first image had mode 0700 on / and 0600 on alsa.conf,
  blocking UID 1001. Checked the rebuilt Btrfs inode records for / (0755),
  flip-music (0755), alsa.conf and libasound (0644). Symlinks are skipped.
- [x] Follow-up to dev17. Map the builder to 0:0 only for mkfs.btrfs.
  [The image regression](tests/test_rootfs_image.py) caught the previous
  1000:1000 owner on inode 256. The rebuilt image had 207 root-owned
  inodes with unchanged modes. DATA mount options are unchanged.

## Verification for both passes

- [x] Linux host, Debian 13. Added and ran `./tests/host.sh` successfully.
  Covers launcher events, shortcuts and examples, menu, framebuffer handoff
  and RGB565/24/32, all 28 palettes, mixer, startup, rootfs modes, splash,
  USB, shutdown, library, buttons, mapping, title and generated audio.
  Separate fixtures forced DT_UNKNOWN and checked Music input including
  wrap, blanking, repeats, empty list and Options.
- [x] QEMU user mode with `-cpu arm926`. Passed test_launcher.py,
  test_menu.py, test_apps.py and compiled library, buttons, mapping, title
  and theme checks. Compared 90 PPM previews byte for byte across the
  indexed rendering change before later guide and album text changes.
  A separate unoptimized Zig debug link failed on compiler-rt atomics.
  ARM tests passed with the project's `-Os` and assertions enabled.
- [x] Ran `./build.sh --keep-work`. After a missing host m4 stopped flex,
  supplied m4 locally and resumed the build by stages with the checked
  downloads. Verified missing-m4 and existing-output failures separately.
  Kernel 5.15.141-miyoo-flip built with MULTIUSER and upstream warnings.
  Reassembled after the permissions fix. Btrfs check passed. Compared
  zImage and the three static tools with the image contents.
  Local test image 143,654,912 bytes, SHA-256
  `a668056633b143891a6e4263f522b092d6a3e69132744ed64b20b9e0fb40c756`.
  No fresh uninterrupted build after the preflight change.
- [x] test_storage.py passed with the ARM allocator and stock mkfs.fat on
  sparse 2/16/64 GB files including repeated setup, data preservation and
  four rejected layouts. The restored Music ELF resolved its libraries
  and exited with expected code 10 without a keypad. ARM test_player
  passed with fixed-point mpg123 1.34.0 and the image ALSA null sink at
  22.05/44.1/48 kHz, including pause, seek, EOF and corrupt input.
- [ ] Physical original V90 required for SD boot, first setup and privilege
  transitions, LCD and buttons, speaker/jack, screen-off and closed-lid
  playback, USB enumeration, shutdown, RAM, latency and battery measurements.
  No RetroArch, tag or release work.

## Release gates: Flip 1.0 on the original V90

See [the 1.0 review, scope and test matrix](docs/RELEASE-1.0.md). The old
offline migration rehearsal is historical; an in-place updater is not part
of 1.0.

- [ ] Build one release candidate for the original V90 with source and
  notices matching the actual standard image. Keep the 70-core lab image private.
- [x] GBA works via gpSP in dev.27; Pokémon Emerald gameplay and saving
  were confirmed on an original V90 during development.
- [ ] Qualify the exact gpSP build chosen for 1.0 against the remaining
  real-device compatibility, audio, control and save gates.
- [ ] Run the consolidated original-V90 acceptance session against that exact
  candidate, including the bundled native apps and repeat serial handoffs.

### Before publishing any flashable prerelease

- [ ] Audit the exact binaries in the image: record pinned source, redistribution
  terms, notices and embedded ROM/BIOS data. Inclusion in MiyooCFW is not a
  substitute. See the [dev25 SNES and PicoDrive decisions](docs/TIER1-REDISTRIBUTION.md).
- [ ] Boot and smoke-test the exact candidate in ARM926 QEMU (32 MiB), check the
  actual bundled cores, and state what still needs the physical V90.
- [ ] Before publishing, attach the flashable image, matching source archives,
  inventory and SHA-256 checksums. Verify the tag, prerelease label and live
  download links after publishing. A source-only release does not count.

## P0: drag-and-drop homebrew on the original V90

- [x] Copy a supported app package into `DATA/Apps/`, open Apps, and
  press A to launch. No shell wrapper, manual library setup, root login or
  reflash to add an app. Keep existing shell shortcuts working.
- [x] Support documented Flip app bundles and prove an import path for
  selected original MiyooCFW packages without recompiling. Start with musl
  ARM926 and a small shared SDL runtime. Test static legacy binaries on
  their own merits; add an isolated uClibc runtime only for titles that need it.
- [x] Validate an import before installing it; keep `DATA` mounted
  `noexec` and activate vetted executables in a managed app directory.
  Do not run IPK install hooks. Run apps without root, grant only the needed
  device access, and give a clear reason if a package is unsupported.
- [x] On the original V90 running [dev20](https://github.com/taichikuji/Flip/releases/tag/v0.0.1-dev.20),
  Iván confirmed the original GMU m1 and Pixel Reader rev1.1 IPKs both work.
  Pixel Reader is a second graphical app, not an SDL game.
- [ ] Test an original SDL game on the V90: launch, play with physical controls,
  and return cleanly to Flip.
- [ ] Add opt-in persistent app settings, playlists and reading positions.
  The current IPK workspace is temporary.

### Native IPK validation

- [x] Linux host suite, ARM926 menu and launcher event regressions, image
  assembly, read-only Btrfs check and all 239 SYSTEM inode owners.
- [x] [ARM smoke test](docs/BUILD.md#original-ipk-smoke-test) against the
  restored image. GMU m1 and Pixel Reader rev1.1 drew nonuniform 320×240
  frames and returned 0 on simulated Menu. In a separate run GMU opened a
  generated stereo MP3 at 44.1 kHz through SDL dummy audio. Its optional OSS
  mixer was unavailable. This smoke test did not cover real ALSA or volume.
- [x] Rejected malformed input, traversal, links, duplicate files, bad CRC,
  excessive inflation, unsafe arguments and non-ELF targets. Removing SDL
  reported libSDL-1.2.so.0 despite subsequent relocation errors.
- [x] Host supervision with ARM processes and a stand-in display descriptor.
  A SIGKILL crash left no detached writer. A missing display timed out at
  12 s. A running GMU survived past 12 s and exited on simulated Menu.
- [x] Measured allocated file blocks with `du -sk` on host tmpfs at the end
  of extraction. Reproducing the experiment's package copy plus compressed
  tar plus extracted files used 1,140 KiB for GMU versus 708 KiB streamed.
  The same copy pattern for Reader used 4,820 versus 2,332 KiB. These
  exclude process memory and metadata. Median host VmRSS across seven
  QEMU ARM926 Apps previews was 11,496 KiB on 83a1ca3 and 11,548 KiB after
  with one IPK present. This includes QEMU and is subject to host noise.
- [ ] On the V90 with dev20 or newer, measure peak RAM, check volume and audio
  output, and verify recovery from a rejected or interrupted launch. Confirm
  that Flip regains the display and keypad, can reopen Flip Music and can
  shut down normally after the failure.

## RetroArch (required for 1.0)

**Kernel baseline:** Integrate and test RetroArch on the original Powkiddy V90
using the current `main` kernel (`5.15.141-miyoo-flip`). Do not change the
kernel as part of this integration. The [Linux 6.18 port](docs/KERNEL-REVIEW.md)
remains a separate experiment until it is validated on the original V90 and
adopted on `main`.

- [x] Build the [local 70-core Beta 2 comparison](docs/BETA2.md), check
  library and info hashes, select systems inside Games, and use DATA/BIOS.
  Test Gearboy, FCEUmm and Gong via the launcher with simulated devices.
- [x] Attempt all 70 on ARM926 with the minimal probe and the stock frontend.
  Record negative tests and inconclusive startup separately from execution.
- [x] [Wire Games to RetroArch 1.16.0 and Gearboy 3.4.1](docs/RETROARCH.md)
  in SYSTEM. Host tests cover selection, USB exclusion, save paths and
  missing core/BIOS. ARM926 QEMU with simulated R1 tested frontend exit,
  configuration, SRAM and savestate reload. [Platform matrix](docs/CORE-MATRIX.md).
- [x] Match Gearboy header and model overrides, isolate ALSA, and exercise
  the native launcher and picker with ARM RetroArch, including input,
  duplicate filenames, automatic state reload, error recovery and exit.
- [x] Run [candidate probes](docs/CORE-MATRIX.md) outside SYSTEM. Sega CD,
  CPS2 and both Neo Geo modes stopped at missing files. C64 ran on host only.
- [x] Stage pinned sources with `scripts/games-sources.sh`. Verified hashes,
  five frontend patches and the matching GPL texts.
- [x] [Compare RetroArch 1.19.1, FreeChaF and Lutro separately](docs/RETROARCH-AB.md). Keep the stock baseline.
- [x] [Review the 70 pinned core trees and metadata](licenses/Beta2.md).
  Verify source archive hashes, document embedded ROMs and keep parity private.
  Include frontend, Gearboy and applicable metadata notices in SYSTEM.
- [ ] Before publication, verify the default [source submission](licenses/RetroArch.md)
  against the binaries and linked dependencies. Test rebuilding and relinking,
  provide equivalent access to source and complete Mimitchi's final review.
- [ ] Run RetroArch with one lightweight core on the original V90. Verify ROM
  launch, video, audio, physical controls, save persistence and clean return
  to Flip. Measure peak RAM, FPS, audio gaps and stability across the catalog.

- [ ] Ship RetroArch and a small set of V90-tested cores in the Flip 1.0
  image. A fresh install should launch a user-supplied ROM from Games
  without a separate RetroArch download. Do not bundle ROMs or proprietary BIOS files.

### Launcher catalog and process handoff

- [ ] Keep Apps and Games inside Flip Launcher. Games owns its catalog and
  launch flow; it may reuse browser code, but must not launch through
  `/etc/flip-explorer --games`.
- [ ] Make Games a console-first ROM library, not a core picker. Show only
  systems with at least one recognized ROM under `DATA/ROMs`. For example,
  `DATA/ROMs/gba/pokemon emerald.gba` appears once as
  **Games → GBA → Pokémon Emerald**, even when multiple cores support it.
  Press **A** to launch with the saved/system-default core; do not ask for a
  core on each launch. In **X → Game options**, show only installed cores
  compatible with the selected game. If an all-cores view is added, make it
  a separate opt-in action (e.g. **Select**), never the default Games view.
- [ ] Show the last cached ROM catalog immediately when available. Build it on
  first use, refresh once DATA is available at launcher startup and after MTP
  releases DATA, and provide a manual **Rescan** action. Do not rescan on every
  menu entry or game launch; avoid a blocking full scan on the UI hot path.
  Keep the index rebuildable and separate from saved system/game profiles on
  DATA. Use a simple format; do not add SQLite without a measured need.
- [ ] At launch, resolve the saved profile and save the current selection so
  Flip can restore it. Replace the Flip Launcher process with a shared
  `flip-helper` using `exec`, so the launcher does not remain resident while
  RetroArch runs. Reuse the existing supervisor where practical. The helper
  owns device access, process cleanup and the return to Flip; keep
  RetroArch-specific launch logic separate in code, not in another launcher.
- [ ] Preserve the USB/MTP exclusion through game exit, run RetroArch without
  root, and restore display, input and audio on normal exit, failed launch
  and emulator crash. Reopen Flip to the same selection. Do not regress Apps,
  Terminal, Music, saves or savestates.
- [ ] Verify on host and ARM926 that a cached catalog opens without a full
  scan, rescanning does not overwrite profiles, and no launcher process stays
  resident during play. On the original V90, measure cold/warm catalog open
  times and RAM during play; test returning to the same selection after exit
  and failure. Report hardware checks as pending until actually run.

### RetroArch launch options in Flip

- [ ] In Games, press **X** with a ROM highlighted to open **Game options**
  before launch. Press **A** to launch with the saved settings.
- [ ] Set a default core per system and allow a saved per-game override.
  Let users edit it later or reset it to the system default without
  reselecting a core every time.
- [ ] Select compatible user-supplied BIOS files from `DATA/BIOS` where the
  chosen core supports it. Explain missing or incompatible required firmware.
  Add one basic display setting (aspect ratio or scaling); audio drivers and
  advanced RetroArch settings are out of scope for this pass.
- [ ] Apply the effective settings to RetroArch on launch without changing
  unrelated global settings. On the original V90, verify that an override
  applies on the next launch, survives reboot, and leaves other games alone.

### Factory defaults and editable profiles

- [ ] Use **MiyooCFW 2.0 Beta 2 MUSL** as the binary and configuration
  reference, not the 1.3.3-era recommendations. Start GB/GBC on **Gambatte**
  and keep Gearboy available for its existing saves/states. Use **FCEUmm**
  for NES, **gpSP** for GBA and **Snes9x 2005** provisionally for SNES.
  Test PicoDrive against Genesis Plus GX on Mega Drive before changing
  that default; leave arcade defaults alone until tests use matching romsets.
- [ ] Keep system/core mappings, default priority and legacy save layout in
  shipped data, not in C or in branches named after individual cores.
  Remove Gearboy BIOS special handling; use core metadata as a hint and
  let RetroArch/core options decide how to load firmware. Do not remove
  any cores from the 70-core comparison image or change dev21.
- [ ] On a fresh image, a supported ROM or app must launch without editing
  files. Keep the factory settings on SYSTEM and optional documented,
  human-editable launch profiles in `DATA/Config` for games and apps. Use a
  simple line-based format, stable IDs, safe defaults for missing/invalid
  overrides and reset without reinstalling. In-UI changes must write the
  same user profile data. Do not move or overwrite existing game saves.
- [ ] Before calling these defaults fast or stable, compare on the original
  V90 with the same game and scene, no filters or overclock, checking
  audio gaps, FPS, controls, clean exit and saves. Compare Gambatte with
  Gearboy and PicoDrive with Genesis Plus GX. QEMU is not a speed ranking.

## Editable app launch profiles

- [ ] Keep shipped executables and factory launch profiles on SYSTEM. Expose
  editable per-app overrides under `DATA/Config/Apps/`, including profiles
  for bundled apps such as Terminal. Use stable app IDs and a simple format
  with a title, target, arguments, working directory and supported launch
  mode. Seed editable examples without overwriting user changes; use the
  factory profile when an override is missing, invalid or reset.
- [ ] Let users add app profiles for supported trusted scripts, folders and
  IPKs under `DATA/Apps/`. Keep executable selection and settings separate;
  editing a profile is not permission to replace a SYSTEM binary. Keep DATA
  `noexec` and preserve the existing script/package validation boundaries.
- [ ] Route bundled and user-added apps through the same profile resolver
  where practical. The supervisor owns privilege drops and fixed device
  capabilities; DATA profiles cannot grant root or inject a loader/preload
  environment. Boot, recovery, USB and power are not user app targets.
- [ ] Move Terminal-specific launch details out of the launcher/supervisor
  into its shipped package profile or adapter. Keep the pinned `st-sdl`
  binary, patch and PTY/device handling until the unpatched alternative
  passes the same tests; editable profiles are not a reason to drop the patch.
- [ ] Test editing and resetting a bundled profile, adding an app via DATA,
  invalid profiles and privilege refusal, and Terminal keyboard, shell and
  clean return on ARM926 and the original V90.

## Standalone emulators (separate from RetroArch)

- [x] [Inventory the official MiyooCFW V90 images](docs/MIYOOCFW-EMULATORS.md)
  to distinguish shipped binaries, menu entries and Libretro cores.
- [ ] Evaluate one standalone emulator at a time. Verify source and license,
  ARMv5TE and runtime dependencies, then test controls, audio, saves, memory
  and clean return to Flip Launcher on the original V90. Keep optional
  candidates separate from the RetroArch milestone.

## Explorer and Terminal

### Explorer

- [x] Browse `DATA` with the D-pad: open folders, go back, page through
  long directories, and show file names and sizes. Keep system and hidden
  paths out of the normal view and do not follow links outside DATA.
- [x] Create empty files and folders, and rename files or folders in place.
  Reject invalid names and name collisions without overwriting existing files.
- [x] Open and edit plain-text files with an on-screen keyboard. The editor may
  be part of Explorer or a separate native app. Support cursor movement,
  newlines, backspace, save and cancel. Warn about unsaved changes; reject
  unsupported or oversized files without modifying them.
- [x] Save text safely: preserve the old file if writing or saving fails,
  and test interrupted saves, full storage, and naming conflicts.
- [ ] Verify the complete flow on the original V90: create a folder, create
  and edit a file in it, rename it, reopen it after reboot, and confirm the
  contents survived. Deletion, copy and move are not required for this pass.

### Terminal

- [x] Reuse MiyooCFW's [Simple Terminal (st-sdl)](https://github.com/Apaczer/miyoo_st-sdl)
  with its on-screen keyboard. Bundle a verified build and its notices, run
  commands without root, and return cleanly to Apps.
- [x] On the V90, ran a command as non-root, tested Shift, Backspace and
  Enter, and confirmed exiting releases the screen and controls.

## USB and volume labels

- [ ] Verify on the V90 that USB Tools → File Transfer exposes the real **DATA**
  volume over MTP. Upload a file larger than 4 MiB, turn USB off, reboot and
  verify its checksum. Also verify switching back to Serial Console.
- [ ] Verify a clean install uses **BOOT**, **SYSTEM** and **DATA**.

### Verification against db5b338

- [x] No pending Explorer or Terminal changes in the checkout. Kept the
  partition layout, mount checks, MTP configuration and labels from db5b338.
  Fixed the BusyBox launch arguments so setpriv runs before uMTPrd. Explorer
  refuses an active transfer and holds the USB switch lock while open.
- [x] Linux host suite including boot checkpoints, first-use and ready DATA
  paths, USB mode switching, safe shutdown, homebrew supervision and Music.
  Editor regressions include insufficient space after a partial write,
  interruption, failed sync or rename, read-only files and stale contents.
- [x] ARM926 QEMU with a real host PTY and the image's st-sdl and BusyBox.
  D-pad input, Shift, erase, Enter, `id` as UID 1002 and simulated center exit.
  Fixed the cursor-position report requested by BusyBox ash.
- [x] Host and ARM key sequences created and renamed entries, edited text,
  saved, cancelled, rejected invalid content and traversed 2,048 entries.
  Reviewed software-rendered 320×240 browser and editor frames.
- [x] uMTPrd under ARM QEMU advertised one DATA store. Transferred 5,243,007
  bytes both ways and compared all bytes again after responder restart using
  packet sockets. Separately verified that payload size with the real FAT
  formatter and allocator on sparse 2, 16 and 64 GB images.
- [x] Full SD image assembled with the existing V90 kernel and matching
  modules. Checked BOOT, Btrfs SYSTEM, 254 root-owned inodes and DATA.
  Checked a 2 GB legacy image with FLIPBOOT, FLIPROOT and FLIPDATA. Repeated
  probe, prepare and finish left the whole image hash and a 6 MiB file intact.
- [x] ARM menu, launcher, Music decoding to ALSA null, and original GMU and
  Pixel Reader smoke tests with dummy SDL.
- The [physical test procedure](docs/USB.md#original-v90-checks-for-mimitchi-and-iván)
  was not recorded against this historical build. See the [later physical smoke checks](#physical-smoke-checks-already-confirmed)
  for the maintainer's confirmation on the original V90. Q90 is a reference only.

## Original V90 kernel review · 2026-12-16

- [x] [Audited main a00b255 and compared 5.15, 6.12 and 6.18](docs/KERNEL-REVIEW.md).
  Keep 5.15.141-miyoo-flip for now. Target 6.18.y for a separate port.
  Upstream 5.15 is EOL.
- [x] Built isolated 6.18.68 upstream and vendor link experiments. Verified
  common SYSTEM, BOOT file changes and A/B/A rollback with FAT32 DATA on
  a sparse image. Host and ARM926 user-mode regressions passed.
- [ ] Review driver lifetime, DMA, DT bindings and serial recovery before
  hardware trials. [Measure on an original V90](docs/KERNEL-REVIEW.md#hardware-gate-for-mimitchi-and-iván)
  before changing defaults. Neither candidate has booted in this review.

## Original V90 game validation

Evidence: [dev22/dev23 hardware runs](docs/V90-HARDWARE-VALIDATION.md).

- [x] Boot dev23 with SquashFS and measure idle RAM against dev22.
- [x] Reproduce the stock gpSP OOM with a real 16 MiB GBA game.
- [x] Verify the temporary 4 MiB gpSP reaches gameplay, returns to Flip,
  and reloads SRAM and a savestate in an isolated test slot, with no swap.
- [ ] Compare sustained gameplay and audio in the same walking/running route;
  retain FPS dips and audio issues even when the average is near 60.
- [x] Clear the helper's child-subreaper flag before returning to Flip.
  Confirmed the old launcher adopted the USB serial shell on the V90, and
  verified the fix in the real exec/return test on host and ARM926.
- [ ] Verify on the V90 that USB serial survives three consecutive game
  exits and a cable reconnect without re-enabling Serial.
- [x] Run Resident Evil 3: Nemesis without an official BIOS. At 600 MHz it
  ran noticeably better but still slowed down. PS1 remains experimental;
  expect bugs. See [the dev.27 PS1 notes](docs/RETROARCH.md#cpu-frequency-by-core-original-v90-family).
- [x] Power off and back on, then relaunch Nemesis. The observed performance
  improvement with the saved 600 MHz setting persisted.
- [ ] Validate PCSX ReARMed with real PS1 content on the V90, including
  streaming, audio, exit and memory-card persistence.

### Physical smoke checks already confirmed

Maintainer observations on development builds, 2026-12-18. These are smoke checks, not a sign-off for the exact release candidate.

- [x] Play Pokémon Emerald on the original V90. Gameplay was noticeably better, with occasional slowdowns.
- [x] Save an in-game Pokémon Emerald save on the original V90. Save worked; persistence across a full power cycle was not separately recorded in this check.
- [x] Play music in Flip Music on the original V90. Basic playback worked.
- [x] Transfer a file over USB/MTP and verify it remains intact after shutdown
  and restart on the original V90.
- [x] Exercise Explorer's file editing and Terminal on the original V90.

## Cloud follow-up from 1cc5899764ec95279ee02c817a7ccd4fd4958f3a

[Whole-tree audit, exact evidence, limits and remaining gates](docs/CLOUD-1.0-AUDIT.md).
The earlier mixed implementation/hardware boxes are not a physical sign-off.

- [x] Fetch `origin/main`, record the exact SHA and present a read-only audit
  before editing tracked files; use Beta 2 and pinned launcher/source references.
- [x] Reproduce and fix false safe-removal indication after USB-stop failure;
  leave DATA mounted if a responder may still write. Test USB/unmount/sync
  failures and reboot separately.
- [x] Reject lost evdev frames in Music mapping and eliminate repaints for
  ignored events. New regressions failed before their respective fixes.
- [x] Release the ROM index during native Apps and reload it only in Games,
  preserving selection/profiles and a scan completing while suspended.
  ARM926/32 MiB fixture: 4,096 nested paths, anonymous PSS 484 → 56 KiB;
  RSS 620 → 188 KiB. VmHWM still includes the earlier index load.
- [x] Replace idle one-second polling with the ten-second battery deadline;
  keep the 250 ms worker interval. Same 10.2-second host fixture started
  11 polls before and two after. No battery-life claim.
- [x] Build both standard images in stages with pinned tools and the same V90
  kernel/modules; inspect final image geometry and all 286 root-owned inodes.
  Host suite, ARM game/SRAM/state/helper regressions, 32 MiB native fixtures,
  sparse 2/16/64 GB storage, full-image first setup/cold boot/UI halt passed.
- [x] Build the pinned source RetroArch/gpSP recipe twice with identical output
  hashes; stage optional GBA sources; check ARMv5TEJ/non-executable stack,
  ROM tails and controlled synthetic motion with fixed 256 MiB swap.
  The separate three-core candidate image also rebuilt identically twice;
  all 290 inode modes and its installed core passed Cloud checks.
- [ ] Run the single physical original-V90 session on this exact candidate:
  Emerald motion/audio/saves/return, large ROM, serial reconnect/handoffs,
  MTP, native apps, frame tails, real RAM/CPU/SD, headphones/lid and power.
- [ ] For 1.0, complete the SYSTEM corresponding-source, notices and
  relinking review, and choose a license for Flip-owned code.

GBA is playable in dev.27. PS1 remains experimental.

## Native interface follow-up · original V90

- [x] [MinUI source review, gallery and measurements](docs/renders/native-ui.md) against `7a11ba2`.
- [x] Reuse Home lists and button hints across native tools. Remove unused tile drawing and keep existing palette IDs.
- [x] Restore X for console settings and test cancel, save and return with recent games. Keep accented song titles intact.
- [x] Host suite, renderer and title sanitizer tests, ARM builds, ARM926 QEMU interaction tests and 33 matching frames.
- [x] On the original V90, verified in order: LCD, keypad, palette persistence,
  playback with the backlight off, and the power switch sequence (maintainer, 2026-12-18).

## Auto-start the last played game

- [x] Add **Settings → Auto-start last played game** (off by default). On boot, launch the last successfully started game directly without showing the launcher. Opening a different game makes it the next boot target. Only games are eligible: opening a native or third-party app must not replace the saved game or make the app auto-start. Start the game normally; do not auto-load a save state.
- [x] Attempt auto-start only once per boot. Exiting the game returns to the launcher, where the option can be turned off. Keep the setting editable on the SD card so removing it restores the default on the next boot.
- [x] If DATA is mounted and the saved ROM no longer exists, open the launcher and turn auto-start off. If DATA is unavailable or the emulator fails to start, open the launcher without retrying that boot and preserve the setting for the next boot.
- [x] Host and ARM926 tests cover failed exec, no display, signals, changing games, Terminal, missing or unreadable history, absent DATA, a deleted ROM and one attempt per boot. The ARM flow uses a generated GB probe and tests a global auto-load preference without changing it.
- [x] QEMU lab card with the updated binaries and scripts: toggled Settings, shut down and booted again. The lab board without sound devices returned to Flip with the setting intact. With simulated ALSA devices and null audio, the probe opened, Close Content returned to Flip and the toggle could be disabled. [User guide](docs/GETTING-STARTED.md#start-with-your-last-game)
- [ ] Verify on the original V90: option off, direct boot with no launcher flash, return to launcher on exit, a new last-played target, unchanged target after opening an app, SD config recovery, missing ROM, and temporary mount or launch failure.

## Compact SD images by default

- [x] Reserve the same 256 MiB P3 and initialize it after first-boot confirmation. Keep `FLIP_COMPACT=0` for full images.
- [x] Repack verified dev27 BOOT and SYSTEM with the production writer. The full image compressed with `xz -T2 -6` reproduced the published SHA-256. The compact image kept both partitions byte-identical. Raw bytes fell from 412,094,464 to 143,654,912 and XZ bytes from 57,849,416 to 57,809,092.
- [x] Host suite and compact image inspection passed. ARM926 QEMU ran dev27 storage and FAT tools on both layouts with 2, 16 and 64 GB sparse cards. DATA and legacy FLIPDATA retained the test file. Reinitialization was refused.
- [x] Flash the compact dev.28 image and reach Home on the original V90.
- [x] Check `/proc/swaps`: `/dev/mmcblk0p3` active with 262,140 KiB of usable swap.
- [x] Check `df -h`: `/dev/mmcblk0p4` mounted at `/run/flip-data` with 14.4 GiB total.
- [ ] On this compact install, verify a file written to DATA survives another power cycle.

## 1.0 candidate qualification — 2026-12-19

- [x] Add an opt-in three-core compact build and manifest. Retain the two
  existing profiles. Remove temporary build paths from Music diagnostics.
- [x] Verify the compressed image through three normal VM boots, DATA
  persistence, P3 activation and shutdown. Test the read-only serial probe
  on a PTY and a disposable virtual UART card with and without active swap.
- [x] Run host, ARM926 storage, Games, Music, MTP protocol, Terminal and IPK
  regressions. Record the installed gpSP synthetic workload separately.
- [ ] Complete [the physical and distribution gates](docs/RELEASE-1.0.md#what-remains-on-this-exact-card)
  on the original V90 before calling this stable. Earlier device checks
  belong to their original builds.

## v1 offline candidate closure

- [ ] Build a new candidate from current `main`; the previous 13eaf15 XZ
  image predates current launcher cleanup and is not the release candidate.
- [ ] Supply complete corresponding sources, patches, notices and build or
  relink instructions for BOOT, kernel/modules, BusyBox, musl, RetroArch,
  st-sdl, Music and every shared library. A Games-only archive is insufficient.
- [ ] Confirm Flip's own code license separately with the maintainer.
- [ ] Keep gpSP out of public v1 unless its exact image passes physical GBA
  acceptance. If excluded, remove its UI entry and binary from that image.
- [ ] Test one exact rebuilt image on the original V90 and record its SHA.
  Prior host/QEMU results are evidence for unchanged components only.
- [ ] Attach the offline source collection and exact binary inventory to the
  candidate review. Do not label it stable or publish a release yet.

See [the exact-binary and source audit](docs/V1-COMPONENT-INVENTORY.md).
