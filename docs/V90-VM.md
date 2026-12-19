# Run Flip on a virtual V90

The VM boots **the complete Flip disk image** with the filesystems and userspace
from that release. It never writes the original image, touches a host SD device,
or requires a physical console. QEMU starts a separate lab kernel in place of
the V90 bootloader and kernel; the lab kernel must **not** be flashed.

## 1. Build the lab kernel once

On Debian or Ubuntu, install the host tools:

```sh
sudo apt install qemu-system-arm python3 make gcc gcc-arm-linux-gnueabi \
  binutils-arm-linux-gnueabi bc bison flex libssl-dev libelf-dev curl xz-utils
```

From the Flip repository:

```sh
tests/v90-vm/build-kernel.sh .vm-squashfs squashfs
# Only needed to boot Btrfs releases such as dev1–dev3 and dev22:
tests/v90-vm/build-kernel.sh .vm-btrfs btrfs
```

This downloads the same SHA-256-pinned Miyoo Linux 5.15.141 source as Flip.
The two builds are separate: Btrfs must not consume kernel RAM in the SquashFS
baseline. For comparisons between hosts use the same generated `zImage`,
`versatile-pb.dtb` and QEMU version. To match Flip's build compiler instead of
the distro cross-compiler, use the GCC 14.2.0 tarball and SHA-256 pinned in
`build.sh` and set `CROSS_COMPILE` to its absolute
`.../bin/arm-linux-gnueabi-` prefix. Set `VM_KERNEL_ARCHIVE` to reuse a
local copy of the exact source archive. Build output is a new directory so
reruns never replace a previously verified kernel.

On macOS or Windows, build the kernel in Linux (a VM, container or WSL2), then
take the generated kernel directory to the host with QEMU and Python 3.11+.
The boot runner uses only Python's standard library and QEMU; no compiler,
root privileges, Docker or Linux block-device access is needed to run it.
On macOS, Homebrew's `qemu` provides `qemu-system-arm`. The reference run
uses Debian QEMU 10.0.13.

## 2. Boot the release you want

Download an image from [Flip Releases](https://github.com/taichikuji/Flip/releases).
Give the script the original archive (no need to unpack it):

```sh
python3 tests/v90-vm/boot.py ~/Downloads/Flip-v90-dev23.img.xz --kernel .vm-squashfs
python3 tests/v90-vm/boot.py ~/Downloads/Flip-v90-dev3.zip --kernel .vm-btrfs
```

The runner accepts `.img`, `.img.xz` or a ZIP containing one `.img`. It
makes a sparse temporary **2 GiB** card, keeps the image's partition table,
and boots its SYSTEM partition as `/dev/mmcblk0p2`. BOOT and DATA remain
visible through the guest SD controller. Card changes are discarded on exit;
use `--save-card new-test-card.img` to retain the guest's modified copy for
inspection. It will refuse to overwrite a file. It rejects a kernel/filesystem
mismatch before booting rather than silently switching profiles.

On Linux, install the QEMU graphical backend (Debian: `qemu-system-gui`)
if you want a window. On first boot give the virtual card a few seconds to
reach the setup screen; the release's ST7789S module will not load in QEMU
because the lab uses a virtual LCD. This warning is expected.

The QEMU window is the virtual 320×240 LCD. Use **arrows** for the D-pad,
**left Alt/Option** for A and **left Ctrl** for B. QEMU's keyboard shortcuts
can grab or release input; focus the display first. The terminal running the
command is the simulated UART. `--shell` bypasses Flip init to open a console
for diagnostics; a normal boot does not use this flag. In a headless environment
use `--display none --qmp-stdio --serial-log boot.log` and QMP
`screendump` / `input-send-event`. No socket or network service is exposed. For the early dev releases,
BOOT's `FLIPBOOT.TXT` and `FLIPDMESG.TXT` are written to the **copy**
when the release's init runs. None of these commands flash a physical card.

## Dev23 in-place update rehearsal

On 2026-12-17, QEMU 10.0.13 (ARM926, 32 MiB) booted the public dev23 image
and the same card with a candidate SYSTEM containing the ARM
`flip-helper` from `e2b18fa`. Only the SquashFS partition (p2, LBA 18432,
320 MiB) was written. Hashes of the whole card before and after each write
matched outside p2, including MBR, BOOT and DATA. Both normal boots rendered
the same 320×240 launcher framebuffer.

- The candidate booted twice; the helper checksum changed to the expected
  candidate value. DATA mounted read-write, and six fixture files (profile,
  SRAM, savestate, app, music and ROM) retained their exact bytes.
- A truncated candidate with the wrong SHA-256 was rejected before any write.
- A simulated interruption after writing 2 MiB was recovered by restoring
  the original SYSTEM from the host. An intentional rollback also booted with
  the original helper and preserved the fixtures.

This was an offline VM experiment, not an installer. A partial write can leave
SYSTEM unbootable until the host restores the backup. It does not validate
on-device updates, automatic rollback, signatures, or a physical SD card.
The lab kernel was unchanged and does not model the V90 bootloader.

## 3. Run comparable memory, video and audio tests

`bench.py` runs the real RetroArch/core from SquashFS but bypasses the
launcher, uses a disposable FAT32 test disk and uses SDL dummy/ALSA null.
It is deliberately separate from the complete-image boot workflow. On Linux,
install `mtools` and Zig 0.15.2, plus the same SDL 1.2 ARM headers used by
the ARM smoke tests:

```sh
curl -fL https://deb.debian.org/debian/pool/main/libs/libsdl1.2/libsdl1.2-dev_1.2.15+dfsg2-8_armel.deb -o sdl.deb
echo 'edc2aadd2b56c9809aee8fad31f8256d1519374406415cac1fb81c20e6799113  sdl.deb' | sha256sum -c
dpkg-deb -x sdl.deb sdl-headers
zig cc -target arm-linux-musleabi -mcpu=arm926ej_s -O2 -shared -fPIC -s \
  -I sdl-headers/usr/include -I sdl-headers/usr/include/arm-linux-gnueabi \
  tests/v90-vm/trace.c -o .vm-trace.so
```

Use the creators' downloads for [BlindJump (GBA)](https://github.com/evanbowman/blind-jump-portable/releases/tag/2021.11.20.0)
and [Celeste Classic (PS1)](https://github.com/wildmonkeydan/ccleste-psx/releases/tag/v1.1).
Keep the PS1 CUE and BIN together in their own fixture directory:

```sh
python3 tests/v90-vm/bench.py --image ~/Downloads/Flip-v90-dev23.img.xz \
  --kernel .vm-squashfs --trace .vm-trace.so --game-dir games/ps1 \
  --rom celeste.cue --core pcsx_rearmed --report out-celeste
```

The benchmark defaults to 256 MiB of disposable virtual swap, matching
Flip's capacity, not its microSD bus or partition layout. Keep that fixed
when comparing profiles. Repeat with a new report directory and **one
change**: `--no-auto-state` isolates the cost of serializing on exit, and
`--core-override` selects a rebuilt core. `--bios-dir` selects local BIOS
fixtures; the same files or the same HLE configuration must be used across an
A/B. `--keys` replays ranges of SDL key codes, one
`first_frame last_frame keycode` per line (e.g. `120 128 13` for Start).
Without a script this is an idle/boot test, not gameplay. For timing and
memory comparisons leave `--audio` off (the default). In a separate pass,
repeat the same inputs and settings with `--audio` to inspect PCM. Capture
writes PCM to the guest FAT payload; it adds I/O and memory pressure, so use
these runs for audio analysis, not for ranking frame timings. Use the same
host and QEMU version, run one guest at a time and do at least three repeats
before ranking timing.

The report records exit status, OOM, RSS, available memory, swap counters,
SDL presentation intervals and optional PCM format/frame counts. It exits
nonzero if RetroArch fails, the SDL trace contains fewer than two
presentations, or its timestamps do not strictly increase. The JSON and
logs are retained for diagnosis. Keep games, BIOS, saves and recordings
out of Git. The QEMU shell is for controlled test
images, not a sandbox for running untrusted binaries.

## What matches the hardware

| Feature | Virtual V90 |
| --- | --- |
| CPU and memory | One ARM926EJ-S (ARMv5TE), 32 MiB physical RAM before kernel reservations. The amount Linux exposes is recorded; it need not equal the physical V90's MemTotal. |
| Storage and startup | Identical release bytes, MBR, filesystems, init and apps. The complete-image runner uses an emulated PL181 SD controller with a one-bit bus in the guest DT, not the F1C100s controller's speed or latency. |
| Display and keys | PL110 320×240 at 16 bpp and PS/2 input exposed as `miyoo_keypad` in the **lab kernel**. This tests program output and control flow, not the actual ST7789S, the hinge or the front-panel electronics. |
| Audio and performance | The benchmark measures SDL cadence/PCM output and guest pressure; neither mode emulates the V90 codec/speaker, physical SD timing, GPIO, USB gadget, battery or exact CPU cycle timings. |

Upstream QEMU provides the [VersatilePB ARM926 model](https://www.qemu.org/docs/master/system/arm/versatile.html).
The experimental F1C100s fork still lists [LCD, MMC and audio as incomplete](https://github.com/newluhux/qemu-f1c100s),
so it is not the reproducible baseline. QEMU's [instruction counting is not
cycle accuracy](https://www.qemu.org/docs/master/system/invocation.html).
Do not use the reported SDL cadence as V90 FPS, or nonzero PCM to claim
there were no audible dropouts. Physical SD/U-Boot boot, USB enumeration,
LCD behavior, power cutoff, sound and performance are final hardware checks.

## GBA correctness regression reference

The [jsmolka GBA tests](https://github.com/jsmolka/gba-tests/tree/a7113b67e63f83a9b321696ddd7042ccfad6c881)
were run separately from the whole-image lab. On 2026-12-17, QEMU ARM926
**user mode** ran Flip's pinned RetroArch 1.16.0 with the Beta 2 gpSP and
mGBA cores, plus the temporary 4 MiB gpSP variant. Each of the 12 ROMs
outside `unsafe/` got 120 frames with SDL dummy video, ALSA null and no
external GBA BIOS. This is a correctness comparison, not a V90 memory or
performance measurement.

| ROM | Stock gpSP and 4 MiB gpSP | Beta 2 mGBA |
| --- | --- | --- |
| ARM | First failure 225 | First failure 235 |
| THUMB | First failure 225 | First failure 230 |
| Memory | All tests passed | All tests passed |
| BIOS | First failure 001 (no external BIOS supplied) | First failure 001 (same setup) |
| Save: none | All tests passed | All tests passed |
| Save: SRAM, Flash64, Flash128 | First failure 006 in each ROM | Same |
| PPU: hello, shades, stripes | Text, gradient and stripes rendered | Same checks rendered |
| NES (execution from VRAM) | SIGSEGV before the final screenshot in both gpSP builds | All tests passed |

All 11 gpSP screenshots that were produced were pixel-identical between
the two builds, including the failure screens. A matching failure is not
a passing test. The save ROMs exercise low-level storage access rules;
they are separate from the [in-game save and reload](TESTING.md#v90-hardware-validation-dev22-and-dev23)
verified with Emerald. The capture checks do not prove wide compatibility
or hardware-equivalent timing. Do not select mGBA as the V90 default
solely because it passed the VRAM case.

## Synthetic motion fixture

`tests/cores/motion.S` is original test code, not a retail ROM or BIOS. It
fills changing RGB555 stripes once per VBlank, reads the keypad, and reads
its color seed from the final page of a 16 MiB image. It has no retail logo
and expects the same HLE configuration for both core variants. Build outside
Git with the ARM GNU compiler/binutils pinned in `build.sh` (or explicitly
record another compiler):

```sh
mkdir -p work/motion
python3 tests/cores/motion.py --cross "$CROSS_COMPILE" work/motion/motion.gba
python3 tests/v90-vm/bench.py --image reference.img --kernel .vm-squashfs \
  --trace .vm-trace.so --game-dir work/motion --rom motion.gba --core gpsp \
  --core-override dist/games-from-source/gpsp-4MiB_libretro.so \
  --keys tests/cores/motion.keys --frames 600 --report work/motion4-1
```

Keep the default 256 MiB swap and auto-state policy. Repeat in new report
directories three times per buffer, alternating 4/32 MiB, with the same base,
SDL trace, frontend, key replay and no external BIOS. Run one guest at a time
with no other builds. Capture audio separately with `--audio`; this fixture
is deliberately silent, so zero PCM is expected and cannot prove clean audio.
The report now samples PSS and process CPU ticks as well as RSS/HWM,
anonymous RSS, MemAvailable and swap. Sampling itself adds overhead. Do not
compare traces made with different monitor versions.

The [Cloud follow-up](CLOUD-1.0-AUDIT.md) used QEMU 10.0.13, ARM926/32 MiB,
lab kernel SHA-256 `b3fa5278ef626fcf8b1a9cae73209de915bc5a2a4cc00464782c1fd465ab0a7c`,
and baseline image `fc7950f4747e325b7b38050d7f5ca4858f98bdd1ee3dacce366dfa833f5de2d6`.
The minimal ARM probe independently confirmed 119 changed frames in 120;
the benchmark replay is animation with input, not an intro or real gameplay.
All six runs completed 600 emulated frames without OOM. Medians of three
fresh guests per variant:

| gpSP ROM cache | Sampled peak RSS / PSS / anonymous RSS, KiB | Minimum MemAvailable, KiB | Swap pages in / out | SDL p95 / p99, ms | Sampled CPU ticks |
| --- | --- | ---: | --- | --- | ---: |
| 32 MiB | 18,500 / 17,652 / 15,692 | 4,984 | 411 / 2,196 | 5.08 / 12.69 | 263 |
| 4 MiB | 11,416 / 11,412 / 7,228 | 13,868 | 0 / 0 | 6.43 / 12.94 | 205 |

This supports the smaller cache as a memory candidate. The timing tails do
not establish that it is faster, and none of these numbers predicts V90 FPS,
real MHz or MMC behavior. A separate 4 MiB PCM run produced 321,474 stereo
FLOAT_LE frames, all zero as expected. Music's generated sine tests exercise
non-silent decode separately. Emerald motion, speaker/jack audio, saves and
clean return on the real V90 remain the support gate.

For launcher residency on a Linux host, run
`python3 tests/bench_launcher.py --report work/launcher.json`; use
`--source /path/to/clean/baseline` for the other revision. This isolates the
waiting launcher with input/display/native-app fixtures. It does not measure
total native-app memory or hardware launch latency. See the audit for the
separate 32 MiB guest measurements and their limits.
