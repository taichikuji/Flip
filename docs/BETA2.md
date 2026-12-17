# Original V90 · Beta 2 local comparison

Use a **spare card**. The private test image has a 320 MiB SYSTEM instead
of 128 MiB. Flash the whole image. Back up DATA first. Never write it over
a populated card expecting the old partition offsets to work. Kernel,
boot area and firmware interfaces stay on 5.15.141-miyoo-flip.

## Build and play

Follow [the Linux recipe](RETROARCH.md#reproduce-on-linux) with this build
line in place of its default build. It requires a new output file.

```bash
FLIP_PARITY=1 ./build.sh --keep-work dist/games.img
```

Games opens a paginated system/core list. Up/down moves one item, left/right
moves a page. A selects a core, then a directory or matching file under
DATA/ROMs. B returns to the list from its root. 2048, Gong and Mr Boom start
directly. The list reads text only. Each selection runs one frontend process
with one -L argument under the existing USB lock and display supervisor.
The browser filters filename extensions. A matching suffix cannot guarantee
a valid archive, disc set, firmware, mapper or machine configuration.

Put user-supplied firmware in **DATA/BIOS**, beside ROMs. The old factory
config path is rewritten on launch. Move any existing firmware yourself.
Gearboy retains its save paths. Other cores use
`DATA/RetroArch/{saves,states}/.cores/<core>/<relative ROM path>/`.
Enable hidden folders when inspecting the card. Config lives under
DATA/RetroArch. Only cores supporting SRAM or serialization can provide them.
Use R1 twice to return. Dismiss failures with B. A hung core that already
owns the display may require recovery. Avoid untrusted files.

## Provenance and redistribution

The [release inventory](MIYOOCFW-EMULATORS.md) matches all 70 musl filenames.
The release archive SHA-256 is
`901aa22f7c672df97cf33c2ec58d594058c64c634b4c050edbc00919453891c7`.
The musl image is `miyoo-cfw-2.0.0-67298a0_musl-BETAv2.img`.
MAIN contains RetroArch 1.16.0 (SHA-256
`f85e067ea06738159f8e81827ca34c8326dd13c09422a2e2a91bf31a6a7efdb1`),
70 core wrappers and a history shortcut, 70 libraries and 259 .info records.
The info package is 1.16.0.3. Only 70 matching records are installed.
Genesis Plus GX and Wide have different upstream info stems. No global
retroarch.cfg or per-core .opt was found on MAIN. Flip supplies its own
[controls, SDL and ALSA settings](RETROARCH.md#why-this-build).

[Manifest](../scripts/beta2.tsv) columns in order are core stem, picker
label, reported extensions (dash for direct launch), library SHA-256,
original info stem, info SHA-256, Buildroot libretro- package suffix, recipe
revision and reported version. The FreeChaF filter uses metadata because
the standalone probe could not resolve its symbols. The revision is from
[Buildroot fc489c06](https://github.com/MiyooCFW/buildroot/tree/fc489c06805c6e818c30a2e19664a2a6246d7f3e/package).
The suffix printed by many cores identifies that Buildroot tree. It does
not prove a source rebuild matches. The five frontend patches are described
in the linked settings notes. Core patches tune MAME 2000, PrBoom, gpSP,
FCEUmm, PCSX-ReARMed, TyrQuake and both Snes9x variants. PCSX also selects
the old UNAI GPU. The image imports the finished binaries without repatching.

ELF NEEDED entries for the frontend are libc.so, libgcc_s.so.1,
libstdc++.so.6, libSDL-1.2.so.0, libasound.so.2 and libz.so.1.
Across cores the only direct dependencies are libc (68), libgcc_s (31)
and libstdc++ (31). Flip already supplies the musl loader and these libraries
from the same release. Inspect with `readelf -d` on each restored ELF.

**Keep this entire image local.** No core in the table has public release
clearance here. License fields are upstream metadata and can conflict with
source (Gearboy, QuickNES). Check game assets embedded in standalone cores,
machine ROMs, non-commercial and legacy MAME terms, copyrights and third-party
notices individually. For copyleft software supply complete matching source,
submodules, patches, build/install scripts and relinking materials as applicable.
The [default source staging](../licenses/RetroArch.md) covers the frontend
and Gearboy trees only. It cannot authorize distribution of the 70-core image.
The opt-in build keeps the remaining 69 cores and metadata out of the default
package. No ROM sets, external BIOS, keys or fixtures are installed.

## Repeat the ARM926 measurements

After the image checks, use the same root, scratch and work variables.
The source helper needs a new output directory. The Freedoom WAD is only
used in scratch. Run the tests as an ordinary user.

```bash
set -eu
ulimit -c 0
scripts/games-sources.sh "$scratch/sources"
headers=$scratch/sources/Gearboy/platforms/libretro
curl -fLsS https://deb.debian.org/debian/pool/main/f/freedoom/freedoom_0.13.0-2_all.deb -o "$scratch/doom.deb"
echo "2671a19ec2b917e81031ccb067e317d46ea4f3d4591fd8b533248bed7facc4c6  $scratch/doom.deb" | sha256sum -c -
dpkg-deb -x "$scratch/doom.deb" "$scratch/doom"
export FREEDOOM="$scratch/doom/usr/share/games/doom/freedoom1.wad"
# Dinothawr assets by Themaister and Agnes Heyer, CC BY-NC-SA 3.0. Local tests only.
curl -fLsS https://codeload.github.com/libretro/Dinothawr/tar.gz/33fb82a8df4e440f96d19bba38668beaa1b414fc -o "$scratch/dino.tgz"
echo "092c5c97b73605747baa4cfb3156c7ff80ba2128618ee1cc4d8f12900a0d374b  $scratch/dino.tgz" | sha256sum -c -
mkdir "$scratch/dino" "$scratch/logs"
tar xzf "$scratch/dino.tgz" --strip-components=1 -C "$scratch/dino"
export DINOTHAWR="$scratch/dino/dinothawr"
python3 tests/cores/catalog.py "$root" "$headers" >"$scratch/probe"
TEST_FRONTEND=1 LOG_DIR="$scratch/logs" python3 tests/cores/catalog.py "$root" "$headers" >"$scratch/frontend"
python3 tests/cores/report.py "$root" "$scratch/probe" "$scratch/frontend"
```

The recorded local build used a clean checkout at 38c1c0d, cached verified
downloads and the unchanged compiled kernel from the previous build. Rebuilt
userspace and assembled the image from the build script's parity step onward.
Image SHA-256 `13395185571853cb9379d53fcb9cae0dfcee49a2d89b8c8f20cee1ea37e97850`
(344981504 bytes). Filesystem IDs and timestamps can vary across builds.

The native launcher and Explorer with injected keypad/display ran the
restored shell gate and runner with ARM RetroArch under QEMU. Gearboy
exercised input, duplicate names, state reload, error recovery and R1.
FCEUmm selected an uppercase NES file and wrote a separate state. Gong
started without a file. Real framebuffer grants, speaker output and power
cycling remain [hardware checks](RETROARCH.md). Host suite, ARM launcher,
menu, storage, MTP (5243007 bytes and restart), terminal and isolated
Music playback passed. No device performance data.

## Results

87 cases across 70 libraries. The tiny loader reached retro_init on 69,
66 also deinitialized cleanly without a game. FreeChaF failed relocation
(string_to_lower) in isolation but ran under RetroArch. Each probe requested
120 calls. Numbers are non-null frames / sampled changes / stereo samples.
Parentheses show nonzero process status (3 reject, -11 crash, 127 loader).
The arrow gives a separate run with stock RetroArch, SDL dummy, ALSA null
and --max-frames 120. **end** requires status zero, PCM initialization and
the content runtime log. It can include silence or a firmware screen.
Timeout is 25 seconds. The runner continues after failures.

53 cores reached end at least once. The other 17 had seven rejections,
eight SIGSEGVs, one timeout and one early exit. Invalid media can trigger
these results. An input rejection alone does not establish a core defect.
TIC-80 and ScummVM change counts varied between runs.

Of the 53, 38 accepted synthetic programs, media or board loops. Dinothawr
ran its own data, three ran integrated games and eleven only handled empty
media, headers or menus (81, cap32, handy, minivmac, pokemini, quasi88,
scummvm, theodore, vecx, vemulator and x1). For stronger execution evidence
look for the Gearboy SRAM and PS1 RAM markers, or repeated changes matching
a generated pattern (gpSP, mGBA, FCEUmm, both Snes9x, WonderSwan, Stella,
Fuse, Retro8, JAXE, LowRes NX and TIC-80). Static callbacks alone cannot
confirm execution. PrBoom ran Freedoom before failing at shutdown.
A bare CDG failed before adding an ffmpeg-generated MP3. Lutro looks for
main.lua and needs the load/update callbacks. The final rows use the
corrected fixtures. Dinothawr without data remains a negative control.
No physical V90 validation. Firmware paths include optional and alternative
files listed by upstream. A dash means no path listed.

|Core / reported version|Init|Probe → RetroArch|Limit / evidence|Firmware paths in info|License in info|
|---|---|---|---|---|---|
|`2048` 2048 v1.0 fc489c06|yes|--builtin 120/0/0 → end|–|–|Public Domain|
|`cap32` cap32 4.5.3 fc489c06 LO|yes|--builtin – (-11) → end|no disk, startup only|–|GPLv2|
|`mame2000` MAME 2000 0.37b5 fc489c06|yes|pacman.zip – (-11) → SIGSEGV|synthetic chips crash|–|MAME|
|`mame2003` MAME 2003 (0.78) 0.78 fc489c06|yes|pacman.zip 119/1/94248 → end|–|–|MAME|
|`mame2003_plus` MAME 2003-Plus  fc489c06|yes|pacman.zip 120/1/95040 → end<br>sf2.zip 120/1/96000 → end<br>ssf2.zip – (3) → reject<br>nam1975.zip – (3) → reject|CPS2 lacks ssf2.key, Neo Geo lacks BIOS and samples|–|MAME Noncommercial|
|`arduous` arduous 0.1.0|yes|test.hex 120/0/96000 → end|–|–|GPLv3|
|`stella2014` Stella 2014 3.9.3 fc489c06|yes|probe.a26 120/119/75480 → end|–|–|GPLv2|
|`a5200` a5200 2.0.2  fc489c06|yes|test.a52 120/1/88200 → end|–|5200.rom|GPLv2|
|`prosystem` ProSystem 1.3e fc489c06|yes|probe.a78 120/0/62880 → end|–|7800 BIOS (U).rom|GPLv2|
|`atari800` Atari800 3.1.0 fc489c06|yes|test.a52 120/0/0 → end|–|5200.rom, ATARIBAS.ROM, ATARIOSA.ROM, ATARIOSB.ROM, ATARIXL.ROM|GPLv2|
|`handy` Handy 0.97 fc489c06|yes|test.lnx 120/43/96157 → end|header only|lynxboot.img|Zlib|
|`cannonball` Cannonball git|yes|test.game – (3) → reject|no OutRun chips|–|Non-commercial|
|`nxengine` NXEngine 1.0.0.6|yes|Doukutsu.exe – (3) → reject|no Cave Story assets|–|GPLv3|
|`chailove` ChaiLove 1.2.1 fc489c06|yes|test.chai 120/0/0 → SIGSEGV|SDL initialization fails in frontend|–|MIT|
|`freechaf` unresolved|link error|test.chf – (127) → end|stock frontend provides symbols, experimental HLE|sl31253.bin, sl31254.bin, sl90025.bin|GPLv3|
|`jaxe` JAXE 1.0 fc489c06|yes|test.ch8 120/52/90909 → end|–|–|MIT|
|`gearcoleco` Gearcoleco 1.0.1|yes|probe.col 120/0/88073 → end|no firmware, boot uncertain|colecovision.rom|GPLv3|
|`dinothawr` Dinothawr v1.0 fc489c06|yes|dinothawr.game 120/0/88200 → end<br>--builtin – (3) → reject|works with upstream data only|–|Non-commercial|
|`prboom` PrBoom v2.5.0 fc489c06|exit crash|doom1.wad 123/0/88200 (-11) → SIGSEGV|Freedoom, crash in DoomDeinit|–|GPLv2|
|`vemulator` VeMUlator 0.1|yes|test.vms 120/0/120 → end|blank VMU|–|GPL v3|
|`bk` bk v1.0 fc489c06|yes|test.bin – (3) → reject|missing bk/MONIT10.ROM|bk/B11M_BOS.ROM, bk/B11M_EXT.ROM, bk/BAS11M_0.ROM, bk/BAS11M_1.ROM, bk/DISK_327.ROM, bk/BASIC10.ROM, bk/FOCAL10.ROM, bk/MONIT10.ROM|BSD|
|`reminiscence` REminiscence 0.3.6|yes|level1.map – (-11) → SIGSEGV|no Flashback resources|–|GPLv3|
|`gw` Game & Watch 1.6.3|yes|test.mgw 0/0/0 (1) → timeout|invalid Lua archive|–|zlib|
|`gambatte` Gambatte v0.5.0 fc489c06|yes|probe.gb 120/1/131599 → end<br>probe.gbc 120/0/131667 → end|–|gb_bios.bin, gbc_bios.bin|GPLv2|
|`gearboy` Gearboy 3.4.1|yes|probe.gb 120/0/88594 → end<br>probe.gbc 120/0/88594 → end|A, SRAM and state verified, optional dmg_boot.bin / cgb_boot.bin|–|GPLv3|
|`gpsp` gpSP v0.91 fc489c06|yes|probe.gba 120/66/131414 → end|–|gba_bios.bin|GPLv2|
|`mgba` mGBA 0.11-dev fc489c06|yes|probe.gb – (3) → reject<br>probe.gbc – (3) → reject<br>probe.gba 120/5/65367 → end|–|gba_bios.bin, gb_bios.bin, gbc_bios.bin, sgb_bios.bin|MPLv2.0|
|`gong` gong v1.0 fc489c06|yes|--builtin 120/119/0 → end|–|–|GPL v3|
|`freeintv` FreeIntv 1.2|yes|test.int – (-11) → SIGSEGV|blank cart, no firmware|exec.bin, grom.bin|GPLv3|
|`jumpnbump` Jump 'n Bump 0.1|yes|test.dat – (-11) → SIGSEGV|no real level data|–|GPLv2|
|`lowresnx` LowRes NX 1.2|yes|test.nx 120/23/88200 → end|–|–|zlib|
|`lutro` lutro 0.0.1 fc489c06|yes|main.lua – (3) → end|main.lua works in RetroArch, probe lacks perf interface|–|MIT|
|`minivmac` Mini vMac b36|yes|test.dsk 119/0/0 → end|empty disk|MacII.ROM|GPLv2|
|`uw8` uw8 0.2.2|yes|test.wasm 120/0/88200 → end|–|–|The Unlicense|
|`mrboom` Mr.Boom 5.3 fc489c06|yes|--builtin 120/15/96000 → end|–|–|MIT|
|`bluemsx` blueMSX git fc489c06|yes|probe.rom – (3) → reject|no Machines or Databases|–|GPLv2|
|`fmsx` fMSX 6.0 fc489c06|yes|probe.rom 118/0/96000 → end|–|MSX.ROM, MSX2.ROM, MSX2EXT.ROM, MSX2P.ROM, MSX2PEXT.ROM, DISK.ROM, FMPAC.ROM, MSXDOS2.ROM, PAINTER.ROM, KANJI.ROM|Non-commercial|
|`gme` Game Music Emulator v0.6.1|yes|test.nsf 120/1/88200 → end|–|–|GPLv3|
|`race` RACE v2.16 fc489c06|yes|probe.ngp 119/0/88200 → end<br>probe.ngc 119/0/88200 → end|–|–|GPLv2|
|`fceumm` FCEUmm (SVN) fc489c06|yes|probe.nes 120/107/95836 → end|–|disksys.rom, nes.pal, gamegenie.nes|GPLv2|
|`quicknes` QuickNES 1.0-WIP 2.0.0-beta-24-gfc489c06|yes|probe.nes 120/0/88065 → end|–|–|LGPLv2.1+|
|`o2em` O2EM 1.18 fc489c06|yes|test.bin – (3) → reject|o2rom.bin missing|o2rom.bin, c52.bin, g7400.bin, jopac.bin|Artistic License|
|`mednafen_pce_fast` Beetle PCE Fast v1.31.0.0 fc489c06|yes|probe.pce 120/0/88117 → end|–|syscard3.pce, syscard2.pce, syscard1.pce, gexpress.pce|GPLv2|
|`quasi88` QUASI88 0.6.4 fc489c06|yes|test.d88 120/5/70844 → end|empty D88, N88 ROMs missing|quasi88/n88.rom, quasi88/n88_0.rom, quasi88/n88_1.rom, quasi88/n88_2.rom, quasi88/n88_3.rom, quasi88/n88n.rom, quasi88/disk.rom, quasi88/n88knj1.rom, quasi88/n88knj2.rom, quasi88/n88jisho.rom|BSD 3-Clause and MAME non-commercial|
|`retro8` retro-8 (alpha) 0.1b|yes|probe.p8 120/59/88200 → end|third-party Lua palette test|–|GPLv3|
|`pocketcdg` pocketcdg git fc489c06|yes|test.cdg 120/14/105840 → end|generated 440 Hz MP3 alongside CDG|–|MIT|
|`pokemini` PokeMini v0.60|yes|test.min 120/0/88200 → end|header only|bios.min|GPLv3|
|`pcsx_rearmed` PCSX-ReARMed r23l fc489c06|yes|probe.exe 1/0/88136 → end|MIPS RAM marker 0x4242|scph5500.bin, scph5501.bin, scph5502.bin|GPLv2|
|`tyrquake` TyrQuake v0.62 fc489c06|exit crash|pak0.pak – (3) → SIGSEGV|empty PAK, missing gfx.wad|–|GPLv2|
|`scummvm` scummvm 2.1.1 fc489c06|yes|--builtin 120/1/0 → end|menu only|scummvm/theme/scummclassic.zip, scummvm/theme/scummmodern.zip, scummvm/theme/scummremastered.zip, scummvm/theme/residualvm.zip, scummvm/theme/gui-icons.dat, scummvm/theme/shaders.dat, scummvm/theme/translations.dat, scummvm/extra/achievements.dat, scummvm/extra/encoding.dat, scummvm/extra/freescape.dat, scummvm/extra/grim-patch.lab, scummvm/extra/monkey4-patch.m4b, scummvm/extra/myst3.dat, scummvm/extra/fonts.dat, scummvm/extra/macgui.dat, scummvm/extra/access.dat, scummvm/extra/cryo.dat, scummvm/extra/cryomni3d.dat, scummvm/extra/drascula.dat, scummvm/extra/hadesch_translations.dat, scummvm/extra/hugo.dat, scummvm/extra/kyra.dat, scummvm/extra/lure.dat, scummvm/extra/macventure.dat, scummvm/extra/mort.dat, scummvm/extra/nancy.dat, scummvm/extra/neverhood.dat, scummvm/extra/queen.tbl, scummvm/extra/sky.cpt, scummvm/extra/supernova.dat, scummvm/extra/teenagent.dat, scummvm/extra/titanic.dat, scummvm/extra/tony.dat, scummvm/extra/toon.dat, scummvm/extra/ultima.dat, scummvm/extra/wintermute.zip, scummvm/extra/mm.dat, scummvm/extra/vkeybd_default.zip, scummvm/extra/Roland_SC-55.sf2|GPLv3|
|`genesisplusgx` Genesis Plus GX v1.7.4 fc489c06|yes|probe.md 120/0/88313 → end<br>probe.sms 120/0/88313 → end<br>probe.gg 120/0/88313 → end<br>probe.cue – (3) → reject|US CD BIOS missing|bios_MD.bin, bios_CD_E.bin, bios_CD_U.bin, bios_CD_J.bin, bios_E.sms, bios_U.sms, bios_J.sms, bios.gg, sk.bin, sk2chip.bin, areplay.bin, ggenie.bin|Non-commercial|
|`genesisplusgxwide` Genesis Plus GX Wide v1.7.4 fc489c06|yes|probe.md 120/0/88313 → end|–|bios_MD.bin, bios_CD_E.bin, bios_CD_U.bin, bios_CD_J.bin, bios_E.sms, bios_U.sms, bios_J.sms, bios.gg, sk.bin, sk2chip.bin, areplay.bin, ggenie.bin|Non-commercial|
|`picodrive` PicoDrive 2.00-alpha1-fc489c06|yes|probe.md 120/0/88200 → end<br>probe.sms 120/0/88200 → end<br>probe.gg 120/0/88200 → end|–|bios_CD_E.bin, bios_CD_U.bin, bios_CD_J.bin|MAME|
|`x1` x1 0.60|yes|test.d88 119/2/87465 → end|empty D88|xmil/IPLROM.X1, xmil/IPLROM.X1T|BSD|
|`gearsystem` Gearsystem 3.4.2|yes|probe.sms 120/0/88073 → end<br>probe.gg 120/0/88073 → end|–|–|GPLv3|
|`smsplus` SMS Plus GX 1.8 fc489c06|yes|probe.sms 120/0/88200 → end<br>probe.gg 120/0/88200 → end|–|bios.sms, BIOS.col|GPLv2|
|`snes9x2002` Snes9x 2002 7.2.0|yes|probe.sfc 120/119/64162 → end|–|–|Non-commercial|
|`snes9x2005` Snes9x 2005 v1.36 fc489c06|yes|probe.sfc 120/119/64162 → end|–|–|Non-commercial|
|`potator` Potator 1.0.5  fc489c06|yes|test.sv 120/0/88200 → end|–|–|Public Domain|
|`theodore` theodore 2.0.0-beta-24-gfc489c06|yes|test.m7 120/57/52920 → end|empty cartridge|–|GPLv3|
|`numero` Numero 1.1 fc489c06|exit crash|--builtin 120/0/0 (-11) → SIGSEGV|no TI ROM or program|ti83se.rom, ti83plus.rom, ti83.rom|GPLv2|
|`tic80` TIC-80 1.0.0-dev ()|yes|test.tic 120/46/88200 → end|–|–|MIT|
|`vaporspec` Vaporspec 1.0 fc489c06|yes|test.vaporbin – → early|blank input exits without frames|–|MIT|
|`vecx` VecX 1.2 fc489c06|yes|test.vec 120/72/105840 → end|header stub|–|GPLv3|
|`wasm4` WASM-4 v1 fc489c06|yes|test.wasm 120/0/0 → end|–|–|ISC|
|`ecwolf` ecwolf v0.01|yes|test.wl6 – (3) → reject|missing ecwolf.pk3 and game data|ecwolf.pk3|BSD/LGPL|
|`mednafen_wswan` Beetle WonderSwan v0.9.35.1 fc489c06|yes|probe.ws 120/119/87597 → end<br>probe.wsc 120/119/87597 → end|–|–|GPLv2|
|`xrick` xrick 021212-Dev|yes|test.zip – (3) → reject|no game data|–|GPLv3|
|`fuse` fuse 1.6.0 fc489c0|yes|probe.z80 120/119/105702 → end|–|fuse/128p-0.rom, fuse/128p-1.rom, fuse/trdos.rom, fuse/gluck.rom, fuse/256s-0.rom, fuse/256s-1.rom, fuse/256s-2.rom, fuse/256s-3.rom|GPLv3|
|`81` EightyOne 1.0a fc489c0|yes|test.p 120/16/105840 → end|empty snapshot|–|GPLv3|
