# Local Tier 1 test image (original V90)

This is a local, personal, noncommercial test build. Do not upload or
redistribute the resulting image. It includes restricted Snes9x and PicoDrive
cores (see [the notices and source pins](../licenses/Beta2.md)). It is not a
release candidate for public distribution. It adds no separate ROM/BIOS
files, but [the ELF audit](TIER1-REDISTRIBUTION.md) found an embedded
DSP‑1B dump in the two stock Snes9x cores and post-boot RAM data in RACE.

On x86-64 Linux, use the Flip checkout that contains this script. Install
Python 3.11+, `btrfs-progs` and `squashfs-tools` (with LZ4), and put [Zig
0.15.2](https://ziglang.org/download/) on PATH. The output folder must support
sparse files and hard links and should have 2 GiB free. No sudo or mounts are
needed.

1. Save your existing private **Flip-v90-dev24-GBA-Mix.img.xz** as-is.
2. Download the **MiyooCFW.2.0.0-beta-2-67298a0.zip** asset from the
   [official Beta 2 release](https://github.com/TriForceX/MiyooCFW/releases/tag/2.0.0-beta-2)
   without extracting it.
3. Build a new image. The script checks both input hashes and all imported
   core and metadata hashes before creating the final output.

```sh
python3 scripts/build-tier1-lab.py \
  Flip-v90-dev24-GBA-Mix.img.xz \
  MiyooCFW.2.0.0-beta-2-67298a0.zip \
  Flip-v90-Tier1-local.img
```

Record the SHA-256 printed at the end. Nothing is written to either input or a
physical device. Only SYSTEM in the new image changes; the partition table,
BOOT and SWAP bytes are preserved. For a hardware test, use a spare backed-up
microSD, never the existing DATA card. Copy only your own ROMs and any necessary
user-supplied BIOS onto the new DATA partition after setup.

Included cores: Gambatte, Gearboy, the existing 4 MiB gpSP, FCEUmm, QuickNES,
Snes9x 2002/2005, PicoDrive, Beetle PCE Fast, PCSX ReARMed, RACE, Beetle
WonderSwan, Handy, Stella 2014 and PokeMini. Inclusion means they are available
for testing, not verified support or performance on the physical V90.

## 32 MiB VM check

The ARM926 VersatilePB guest ran [GBAtris 1.0](https://github.com/jtsiomb/gbatris)
and [Celeste Classic PS1 v1.1](https://github.com/wildmonkeydan/ccleste-psx/releases/tag/v1.1).
Two runs per cell, 600 requested frames per run, same input sequence and
fixtures, QEMU 10.0.13, SDL dummy, ALSA null, and no proprietary BIOS. The
A/B used the dev24 Mix SYSTEM and the hash-verified Beta 2 PCSX ReARMed
through `bench.py --core-override`. GBA used the built-in 4 MiB gpSP.
This is a memory/exit comparison, not a physical V90 frame-rate or audio test.

| Core and exit config | 0 MiB swap | 256 MiB swap |
|---|---|---|
| gpSP, automatic state | 2/2 clean; about 10.4 MiB peak RSS | 2/2 clean; about 10–11 MiB peak RSS, zero swap reads and writes |
| PCSX ReARMed, automatic state | 2/2 OOM (signal 9) near exit | 2/2 clean, 2,629–2,886 pages written to swap |
| PCSX ReARMed, no automatic state | 2/2 clean; 20.5–21.0 MiB peak RSS | 2/2 clean, 1,627–1,835 pages written to swap |

Peak on clean runs was read with `getrusage` at process exit using an
instrumented lab trace. With 256 MiB of swap the interval from the final SDL
presentation to process exit was 0.26–0.40 seconds without the automatic
state, versus 0.92–1.37 with it. This includes the rest of shutdown and is
not an isolated serializer timer. Do not compare presentation timing
between completed and truncated runs.

The factory RetroArch preset now disables only **automatic states on exit**
for PCSX ReARMed. Manual states and memory-card saves are not disabled; the
launch wrapper applies the preset through a disposable config so other cores
keep their existing settings. Flip still enables its 256 MiB swap by default.

For the single physical pass: confirm GBA text with Mix and Core Aspect, then
run the same moving scene with audio in SNES and Mega Drive, and check PS1
starts, loads its stages, and returns to Flip from **Centre → Close Content**.
For persistence, use the game's own save/memory-card function and reopen it.
No performance or compatibility claim is made for games not tested.
