# Original V90: Cloud audit and hardening

Read-only baseline: fetched `origin/main` at
`1cc5899764ec95279ee02c817a7ccd4fd4958f3a`, equal to the requested reference.
The report was presented before tracked files changed. Work ran entirely in
Codex Cloud, Debian 13; no personal VM or physical handheld was accessed.
File/line references below refer to that baseline. This is not a 1.0 sign-off.

## Priorities established before editing

| Priority | Evidence and reproduction | Minimum change and check |
| --- | --- | --- |
| Release blocker | `rootfs/etc/flip-shutdown:18` ignores USB-stop failure. Inject failure with otherwise successful unmount/sync: the backlight still goes off. A responder may still own DATA. | Do not unmount DATA or announce safe removal unless USB stopped. Inject each failure independently, including reboot. |
| Distribution blocker | `scripts/build.py:241`, `licenses/RetroArch.md:13`: hashes pin imported binaries but the staged Games sources do not cover all SYSTEM dependencies or prove reproduction of inherited binaries. No top-level license for Flip-owned code. | Keep publication gated on corresponding sources, effective configuration, notices and relinking; maintainer decides the project's license. |
| GBA gate | `scripts/standard-cores.txt:1` contains only Gambatte/Gearboy. The pinned source recipe exists but is not a qualified GBA release. | Build both gpSP cache sizes with identical inputs, repeat from clean directories, run ARM regressions, then one physical acceptance session. |
| Reproduced input fault | `src/music/button-menu.c:29` accepts A/Down between `SYN_DROPPED` and `SYN_REPORT`; a lost frame changes the draft and attempts a save. | Discard the lost interval. Host/ARM event regression. Ignored events also need no repaint. |
| Measured residency | `src/games.c:386`, `src/launcher.c:444`: the ROM index remains in the waiting launcher throughout native apps. With 4,096 nested names, initial host medians added about 420 KiB anonymous PSS versus an empty index. | Release paths/table before Apps executes; reload the cached index on displaying Games. Preserve selected path, profiles and pending rescan. |
| Measured wakeups | `src/launcher.c:307`: 11 poll calls begin during 10.2 seconds idle, despite a 10-second battery interval. | Use the next battery deadline, retaining at most 250 ms while a scan runs. Same fixture starts two polls (one timeout). Keys still wake poll immediately. |

## Whole-tree audit coverage

- **Build/ABI:** checked every build recipe, hash manifest and source-staging
  path. Zig 0.15.2 targets `arm-linux-musleabi`, `arm926ej_s`, `-Os`; kernel
  GCC 14.2.0 and source are pinned. Kernel/modules share
  `5.15.141-miyoo-flip`. Original U-Boot/DTB and imported SDL/ALSA/musl/tools
  remain Beta 2 artifacts; hash identity does not certify their build history.
  The full image is not byte reproducible: SquashFS timestamps still vary.
- **Boot/storage/power:** traced `flip-init`, `flip-data`, `storage.c`,
  `flip-swap`, checkpointing and shutdown. SYSTEM stays read-only SquashFS
  LZ4/64 KiB; P3 is 256 MiB swap and P4 DATA is last. Geometry, pending
  headers, direct parent-disk reads and kernel partition extents gate setup.
  Finalized DATA is never reformatted. VFAT is `nosuid,nodev,noexec`, group
  1001 writable; scripts run as UID/GID 1000, Music UID 1001, imported/game
  apps UID 1002, MTP UID 1003 and Explorer UID 1004. Checkpointing still mounts
  BOOT and writes diagnostics on boot/USB transitions; its actual MMC cost
  and interrupted-write behavior remain physical checks, not measured gains.
- **USB/process handoff:** checked gadget lock, FunctionFS detach/sync,
  unprivileged responder, serial PID ownership, scanner lock and marker,
  helper subreaper cleanup, device restoration and clock lease recovery.
  Games execs the helper: the launcher is absent during play. A resumed
  launcher clears subreaper state. Host/ARM tests cover failed launch,
  crash, detached writers, serial adoption and pending MTP rescan. Actual
  USB enumeration/reconnection and the prior physical serial regression
  remain unverified on this candidate. Forced SIGKILL of a lock owner can
  still leave runtime state requiring recovery/reboot; no speculative
  lock-stealing change was made.
- **Launcher/config:** checked bounded app metadata, profile fallbacks,
  cached console-first catalog, rescan, BIOS-pack hints, atomic writes,
  framebuffer handoff and timers. Recovery/settings runs separately, never
  as a second resident launcher. Catalog release preserves the same cached
  selection and does not read the index again until Games is displayed;
  one index read on re-entry trades I/O for lower app-time RAM. An in-flight
  scanner can still finish; this patch does not cancel its storage writes.
- **Native apps:** Music remains fixed-point mpg123 with an 8 KiB PCM buffer,
  256-track/64-album bounds and polling of ALSA descriptors. Screen-off mode
  skips drawing. Mapping now filters dropped input and does not repaint on
  sync/release events. Explorer keeps a bounded page/history and 16 KiB
  editor with original-content checks and atomic replacement. Terminal
  keeps the pinned st-sdl patch and supervisor; temporary IPK settings are
  still not persistent. No decoder, toolkit or background daemon was added.
- **RetroArch/cores:** checked launch settings, per-core MHz lease, ALSA,
  ROM/BIOS resolution, extension-preserving save slots, core isolation,
  global-config copies, SRAM and states. No clocks, global defaults,
  auto-state policy, cache-dropping operation or experimental PS1 support
  changed. QEMU timing/audio observations below cannot settle hardware
  frame pacing or speaker underruns.

## Fixed references and choices

Use MiyooCFW **2.0 Beta 2 MUSL**, Buildroot
`fc489c06805c6e818c30a2e19664a2a6246d7f3e`, not 1.3.3. Retain its matched
boot stack, source recipes and device ABI; adapt its gpSP recipe without
applying old GCC PGO profiles to a new compiler. Do not copy the whole pack,
unknown binaries or proprietary content.

GMenu2X `bb3d31600bcac91ee1ec19c10faba4f621ed3f38` provides navigation and
explicit app settings. Its Miyoo platform uses SDL and direct `/dev/mem`
clock writes with an implicit 720 MHz; neither belongs in Flip's default.
SimpleMenu 10.3 at `57833c1310c70d6c50ebac1807bd9e9226c80634` offers clear
sections/favorites; its Miyoo recipe links SDL, ALSA, SDL_image/ttf and
image/font libraries. Its official ZIP hash and GNU section sizes were
rechecked against [RELEASE-1.0.md](RELEASE-1.0.md). Flip Launcher remains:
its baseline text/data/BSS are 132,432/240/88,656 bytes versus
1,935,805/4,288/4,784,312 for SimpleMenu. Those are sections, not PSS.
No equivalent runtime comparison proves replacing Flip worthwhile.

Jahed `4ca396754698adba6079b005ebc8627e30e81bd4` is an older configuration
reference for explicit save/shutdown feedback; do not import a boot-directly-
into-RetroArch workflow. No independently verifiable NxHope image/source was
available in this Cloud run; previous observations are historical evidence,
not new measurements or redistributable sources.

## Verification and separate size/memory results

Both baseline and final standard images were built in stages with identical
pinned downloads, compiler and V90 kernel/modules. The initial local bison/m4
setup required repair outside the checkout; no uninterrupted full build is
claimed. All 286 final SYSTEM inodes are root-owned with checked modes.
Final image SHA-256:
`ad10f1ea05870af53f4385969ab9e1bd8a0fd3a3954db0473c0a28ca3d17c158`.
Standard remains GB/GBC only.

| On-disk quantity | Baseline | Final |
| --- | ---: | ---: |
| Raw image bytes (includes reserved SYSTEM/swap) | 412,090,368 | 412,090,368 |
| Actual SquashFS filesystem bytes | 8,743,817 | 8,744,273 |
| Stripped launcher ELF bytes | 133,676 | 133,908 |
| Stripped Music ELF bytes | 276,292 | 276,772 |

Launcher BSS is unchanged. Music's actual `.bss` is unchanged at 160,432
bytes; GNU `size` also counts changed RELRO alignment padding as BSS.
These are small disk/code increases for the fixes, not disk savings.

`tests/bench_launcher.py` builds the real launcher with input/display and a
native-app stand-in. Seven fresh processes per case; source hashes and all
runs are retained in its JSON. It measures the **waiting launcher only**,
not total Music/Explorer/Terminal memory. Host glibc retains some freed
allocation pages: nested 4,096-path anonymous PSS was 644 → 352 KiB in the
controlled `-Os` run. Host launch timings collected during build activity
are not used as a latency comparison.

The same fixture was built with Zig ARM926 `-Os` and ran on the same
SquashFS base in QEMU 10.0.13, ARM926, 32 MiB, 256 MiB swap. Medians of
seven runs; short names versus four nested folders:

| Cached paths | Anonymous PSS before → after, KiB | RSS before → after, KiB | VmHWM before → after, KiB |
| --- | --- | --- | --- |
| 0 | 60 → 52 | 196 → 184 | 200 → 196 |
| 256 short | 68 → 52 | 204 → 184 | 208 → 204 |
| 256 nested | 88 → 52 | 224 → 184 | 228 → 224 |
| 4,096 short | 160 → 52 | 296 → 184 | 300 → 296 |
| 4,096 nested | 484 → 56 | 620 → 188 | 624 → 620 |

For nested 4,096 paths, total PSS was 616 → 184 KiB. VmHWM still includes
loading the catalog before releasing it; it does not fall by the live-RAM
saving. Guest MemTotal was 27,964 KiB and swap capacity 262,140 KiB. Global
MemAvailable is affected by retained file cache; the sequential samples
are not an independent paired free-memory benchmark. Both swap counters
stayed zero across this suite. No allocator trimming or kernel-cache flush.

Host suite and ARM926 event/catalog/mapping tests passed. Real ARM frontend
launches verified double R1, SRAM/state reload, overrides and helper exit/
error recovery; the freshly built frontend passed separately. The 32 MiB
guest also passed Music small/full library tests and Explorer's 2,048-entry
navigation, with non-root test directories. Storage tests preserved
5,243,007 fixture bytes across repeat setup on sparse 2/16/64 GB cards and
rejected foreign/old layouts. A complete-image 512 MiB virtual card reached
safe first-boot setup, then cold-booted to Home and halted through the UI.
The lab's missing V90 module/backlight/audio devices are expected; they do
not test physical panel, speaker, power switch or U-Boot.

## GBA candidate and remaining acceptance

The existing source build recipe produced byte-identical RetroArch and
both gpSP variants in two clean directories. Pins, flags, linked dependency
hashes and the build report accompany the candidate. The separate
`scripts/games-sources.sh NEW-DIR --gpsp` submission contains gpSP source,
its free Open GBA BIOS/source, and the same pinned recipes; no retail ROM or
proprietary BIOS is included. This is not the full SYSTEM source submission.

- RetroArch: `810ee817d9c677d61125f41444b08e18b1bc1a05fc375d378d49e2eabc12bb3b`
- gpSP 32 MiB: `d98f387362ad5802e8ea8290911e18b42089ff6b07c81cf27885ef167088d0bc`
- gpSP 4 MiB: `b0235cc22d23420d7cdd496f2bda5a3d4a18bc0bca5aec0d12a04a25c0069f7d`

Both cores identify as ARMv5TEJ soft-float with a non-executable stack.
The 16/32 MiB ROM-tail regression passed for both. Synthetic motion/pressure
results are recorded separately from gameplay; see [the fixture and
repeat commands](V90-VM.md#synthetic-motion-fixture). They do not prove
Emerald correctness, motion speed, audio quality or physical SD behavior.
A separate three-core test image was also assembled twice with identical
SHA-256 `8dd777cde5bf1d30a7d1539c686ba4d8c784fe2b8b8a23b79de77239d46e61af`.
It retains the standard frontend and all non-SYSTEM bytes, and adds only
gpSP 4 MiB, pinned metadata and source/license notices. All 290 SYSTEM inodes
passed ownership/mode checks. The first assembly experiment exposed umask-
restricted executable modes; the builder now sets its extraction umask and
the rebuilt images pass. The installed core passed the synthetic 32 MiB guest
run without `--core-override`. The script rejects the unqualified 32 MiB core
before creating output. See [the offline image recipe](RETROARCH.md#reproducible-cloud-gba-candidate).
GBA is **not supported yet** and PS1 remains experimental.

Use the single [hardware acceptance session](RELEASE-1.0.md#one-hardware-session-for-the-release-candidate)
on the separately assembled GBA candidate image (same final standard base):
record image/core hashes and actual MHz; Emerald town movement and a 32 MiB
ROM with the same BIOS/config; p95/p99, audio, PSS/RSS/HWM/anonymous memory,
MemAvailable, swap I/O, SRAM/state persistence and return to the same ROM;
three serial handoffs plus reconnect; MTP rescan; Music screen-off/lid,
headphones, large directories, Terminal and shutdown. No updater, partition
migration, new overclock/undervolt, release or tag is part of this change.
