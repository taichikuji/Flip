# Original V90 · candidate runs

See the [historical 70-core Beta 2 matrix and repeatable commands](BETA2.md).
The official bundle has 68 cores. The factory order lives in
[`scripts/consoles.tsv`](../scripts/consoles.tsv); the launcher chooses the
first installed core supporting the file extension unless a system or game
profile specifies another one. Explicit choices and per-core save paths are
unchanged when factory priorities change.

## Factory defaults for the original V90

These are practical starting choices for ARM926/32 MiB, not rankings from a
new physical benchmark. The [MiyooCFW Beta 2 changelog](https://github.com/TriForceX/MiyooCFW/blob/master/CHANGELOG.md)
identifies optimizations to FCEUmm, MAME 2000, SNES9x 2002, gpSP and other
cores. The [Miyoo RetroArch guide](https://github.com/TriForceX/MiyooCFW/wiki/RetroArch-Setup#recommended-cores-by-systems)
and [Apaczer's Miyoo comparison](https://github.com/TriForceX/MiyooCFW/discussions/358)
provide device-specific guidance. Existing alternatives remain selectable.

| System | Default | Why / when to switch |
| --- | --- | --- |
| GB / GBC | Gambatte | Miyoo guidance favors speed; Gearboy/mGBA are alternatives. |
| GBA | gpSP | ARM dynarec and Miyoo's optimization; mGBA if a title needs it. |
| NES / Famicom | FCEUmm | Beta 2 optimized it; wider mapper/disk support. QuickNES is lighter for supported NES games. |
| SNES | Snes9x 2002 | Optimized for Beta 2; Snes9x 2005 may suit PAL or compatibility cases. |
| Mega Drive / 32X | PicoDrive | Miyoo guidance favors its performance. 32X has no other bundled core. |
| Sega CD | PicoDrive | Expected lighter option on V90, not measured head-to-head; Genesis Plus GX for compatibility. Supply the correct regional BIOS. |
| Master System | PicoDrive | Miyoo guide calls it faster, particularly with scaling; Gearsystem/Genesis Plus GX are alternatives. |
| Game Gear / SG-1000 | Genesis Plus GX | Miyoo comparison favors it for these systems; Gearsystem and PicoDrive alternatives. |
| Arcade | MAME 2000 | ARM-optimized, low-cost starting point **with a 0.37b5 ROM set**. For MAME 2003-Plus sets (based on 0.78 with additions), select that core in game options; sets are not interchangeable. MAME 2003 also remains available. |
| Atari 5200 | a5200 | Dedicated core, likely lighter; no comparative V90 benchmark. Atari800 remains available. |
| MSX | fMSX | Simpler starting point for common MSX games; no physical benchmark. blueMSX supports more machine variants and requires user-supplied Machines/Databases. |

Single-core systems keep their existing emulator. If a previously played title
used a different automatic core, choose that core again in game options to
access its separate existing saves/states. Changing the default does not
migrate or delete them. The 68 binaries stay unchanged.

See [upstream core sources and terms](../licenses/Beta2.md) for the recorded inputs.

## Earlier individual probes and systems absent from Beta 2

The lab ran original synthetic programs in a minimal libretro host under
QEMU ARM926 using the restored Flip libraries. Each accepted cartridge got
120 retro_run calls. Counts below are non-null video callbacks / changes in
a sampled pixel hash. A static image is inconclusive, and even changes can
be firmware output. Audio counts in the [run log](../tests/cores/results.txt)
are stereo samples submitted, including possible silence. No device FPS,
audio dropouts or RAM measurements are inferred. VICE alone ran natively on
x86-64. These earlier probes ran outside SYSTEM. The decisions in this table describe
their historical stage and do not override the current
[68-core bundle selection](../scripts/bundle-cores.txt) or the checklist.

|Platform|Core and reported version|Fixture and result|BIOS, distribution and decision|
|---|---|---|---|
|PS1|PCSX-ReARMed r23l|probe.exe 1/0, verified MIPS store 0x4242 in RAM|GPLv2, HLE here. Hold for regional BIOS, disc, 3D, audio and memory tests|
|NES / Famicom|QuickNES 1.0-WIP|probe.nes 120/0, NROM only|No BIOS. Hold for mapper coverage and GPLv2 tree with LGPLv2.1+ emulator modules|
|GB|Gearboy 3.4.1|probe.gb 120/0, separate Flip input and save checks|GPLv3+, optional dmg_boot.bin. Test image|
|GBC|Gearboy 3.4.1|probe.gbc 120/0, independent SRAM and input|GPLv3+, optional cgb_boot.bin. Test image|
|GBA|mGBA 0.11-dev|probe.gba 120/5|MPL 2.0, internal boot. Hold for CPU and audio measurements|
|SNES|Snes9x 2002 7.2.0|probe.sfc 120/119|No base BIOS. Non-commercial terms, enhancement chips and sustained load pending|
|Master System|Gearsystem 3.4.2|probe.sms 120/0|GPLv3, internal boot. Hold for actual rendering|
|Game Gear|Gearsystem 3.4.2|probe.gg 120/0|GPLv3, internal boot. Hold for viewport and input|
|Mega Drive|PicoDrive 2.00-alpha1|probe.md 120/0|No BIOS. Non-commercial upstream terms; scrolling workloads untested|
|Sega CD|Genesis Plus GX 1.7.4|probe.cue + data track rejected, bios_CD_U.bin missing|US BIOS required here, E/J for other regions. Non-commercial, disc and CDDA untested|
|PC Engine / TurboGrafx-16|Beetle PCE Fast 1.31.0.0|probe.pce 120/0|HuCard needs no system card. GPLv2 metadata, recipe details in upstream references|
|Neo Geo MVS|MAME 2003-Plus 6c413c2|nam1975.zip euro rejected, sp-s2.sp1 missing|BIOS and complete sets needed; non-commercial terms|
|Neo Geo AES|MAME 2003-Plus 6c413c2|same fixture asia-aes rejected, neo-epo.bin missing|Both modes also lack sfix.sfx, mame.sm1, mamelo.lo and V11/V21–23 audio chips|
|Neo Geo Pocket|RACE 2.16|probe.ngp 119/0|No external BIOS used. GPLv2 recipe; execution unconfirmed|
|Pocket Color|RACE 2.16|probe.ngc 119/0|Same license. Color output unconfirmed|
|WonderSwan|Beetle WonderSwan 0.9.35.1|probe.ws 120/119|No external BIOS. GPLv2+, review recipe and rotation|
|WonderSwan Color|Beetle WonderSwan 0.9.35.1|probe.wsc 120/119|Same license. Verify color modes and key layout|
|Atari 2600|Stella 2014 3.9.3|probe.a26 120/119|GPLv2, no BIOS. Hold for timing and controllers|
|Atari 7800|ProSystem 1.3e|probe.a78 120/0|GPLv2+, optional US BIOS. Hold for rendering|
|ColecoVision|Gearcoleco 1.0.1|probe.col 120/0 without firmware, boot unconfirmed|GPLv3. Require colecovision.rom per metadata and verify keypad|
|Commodore 64|VICE x64 3.10 cd72607|probe.prg 500/358 host only, media detection warnings|GPLv2. ARM build untested; embedded ROMs. Zig C build failed on undeclared strcasestr|
|ZX Spectrum|Fuse 1.6.0|probe.z80 120/119|GPLv3. Keyboard untested; embedded machine ROM|
|MSX|fMSX 6.0|probe.rom 118/0|Non-commercial. MSX system ROMs; cartridge startup unconfirmed|
|PICO-8|Retro8 alpha 0.1b|probe.p8 120/59, scripted palette changes|GPLv3 recipe, third-party runtime. API accuracy and PNG carts untested|
|Arcade / MAME|MAME 2003-Plus 6c413c2|pacman.zip 120/1, Z80 loop|Legacy non-commercial terms. No board BIOS required for this fixture|
|CPS1|MAME 2003-Plus 6c413c2|sf2.zip 120/1, 68000 loop|Same terms. Hold for real workloads and RAM|
|CPS2|MAME 2003-Plus 6c413c2|ssf2.zip rejected, ssf2.key missing|Same terms. No keys supplied|

Board names select a driver. The generated ZIPs contain original loops and
blank chips, hence expected checksum warnings. They contain no commercial
game data. Negative tests stop at the required missing components.

[Lexaloffle](https://www.lexaloffle.com/pico-8.php) offers a proprietary
runtime. Its Linux and Pi listings establish neither an ARMv5 musl binary
nor permission to redistribute one. Beta 2 actually includes
[Retro8](https://github.com/MiyooCFW/buildroot/tree/fc489c06805c6e818c30a2e19664a2a6246d7f3e/package/libretro-retro8)
at bc388ec7d217a08265d116aaa74afc0ca3f204f5. [FAKE-08](https://github.com/jtothebell/fake-08)
is another independent implementation. Neither is an official PICO-8 core.

## Reproduce

Use the variables from [the image checks](RETROARCH.md#reproduce-on-linux).
The entire musl archive is checked before extracting candidate binaries.
The [Buildroot recipes](https://github.com/MiyooCFW/buildroot/tree/fc489c06805c6e818c30a2e19664a2a6246d7f3e/package)
pin those revisions. Several cores report the Buildroot suffix fc489c06
instead of their source revision. See [Libretro docs](https://docs.libretro.com/library/)
and [core metadata](https://github.com/libretro/libretro-core-info/tree/949b1ff9db5ff6790e78c874c6a16dbe5cf3bb21)
for requirements.

```bash
scripts/games-sources.sh "$scratch/sources"
headers=$scratch/sources/Gearboy/platforms/libretro
python3 tests/cores/extract.py "$work/miyoo.zip" "$scratch/lab"
cores=$scratch/lab/.retroarch/cores
NEO_BIOS=euro python3 tests/cores/run.py "$root" "$cores" "$headers"
NEO_BIOS=asia-aes python3 tests/cores/run.py "$root" "$cores" "$headers" nam1975.zip
git clone https://github.com/libretro/vice-libretro.git "$scratch/vice"
git -C "$scratch/vice" checkout --detach cd72607de795d70fee50b77b8ada053c7847ef55
make -C "$scratch/vice" -j3 platform=unix
bash tests/cores/c64.sh "$scratch/vice/vice_x64_libretro.so" "$headers"
```

Append any fixture names to run.py to select a subset. Inspect each line
for a result, rejection, timeout or process error. The runner continues
after a failed core so the remaining candidates are still measured.
