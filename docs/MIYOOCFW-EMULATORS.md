# Standalone emulators: MiyooCFW V90 reference

This is an inventory of released images, not a plan to bundle their binaries.
RetroArch stays on its own track. Standalone emulators are optional candidates
for Flip; none were installed or run for this comparison.

## Images inspected

- [1.3.3, the official V1 V90/Q90 release](https://github.com/TriForceX/MiyooCFW/releases/tag/1.3.3):
  `powkiddy-q90-v90-cfw-v1.3.3.7z`, archive SHA-256
  `de97e52450cf62e26f0d271de6d05d5d96dde202c22700b423054ba9d3fcdd5f`.
  Read the fourth partition (FAT, label `main`), GMenu2X's emulator shortcuts
  and their targets in `/emus`. All 30 configured targets exist: 29 ARM
  executables and one J2ME shell wrapper.
- [2.0.0 Beta 2, the latest official V2 release](https://github.com/TriForceX/MiyooCFW/releases/tag/2.0.0-beta-2):
  `MiyooCFW.2.0.0-beta-2-67298a0.zip`, archive SHA-256
  `901aa22f7c672df97cf33c2ec58d594058c64c634b4c050edbc00919453891c7`.
  Read the Btrfs `MAIN` partition in both the musl and uClibc images.
  Both have the same four entries under `gmenu2x/sections/emulators`
  and the same 70 Libretro core filenames under `.retroarch/cores`.

In Beta 2, `MAIN/emus` contains only the RetroArch directory. RetroArch and
its last-played shortcut point to files present there. The standalone FCEUX
and Gambatte shortcuts still point to `/mnt/emus/fceux/fceux` and
`/mnt/emus/gambatte/gambatte`, but neither target is on `MAIN` in either image.
Likewise, a filename such as `mame4all.mame2003_plus.ra` is a core shortcut,
not the old standalone MAME4All binary. This establishes what was packaged,
not whether a standalone project is still maintained.

## Platform comparison

| Platform | 1.3.3 standalone launchers | Beta 2 cores actually on disk |
| --- | --- | --- |
| NES / Famicom | FCEUX | FCEUmm, QuickNES |
| GB / GBC | Gambatte, Gambatte SDL/Rumble, OhBoy | Gambatte, Gearboy |
| GBA | gpSP Rumble | gpSP, mGBA |
| SNES | Snes9x4d, PocketSNES | Snes9x 2002, Snes9x 2005 |
| Sega | SMS Plus GX (Master System/Game Gear), PicoDrive (Mega Drive) | SMS Plus, Gearsystem, Genesis Plus GX, Genesis Plus GX Wide, PicoDrive |
| PS1 | PCSX-ReARMed | PCSX-ReARMed |
| PC Engine / TurboGrafx-16 | Temper | Beetle PCE Fast |
| Arcade / Neo Geo | MAME4All, FBA-A320, GnGeo | MAME 2000, MAME 2003, MAME 2003-Plus; no dedicated FBA/GnGeo binaries |
| Neo Geo Pocket | NGPCemu | RACE |
| WonderSwan | Oswan | Beetle WonderSwan |
| Atari | Stella (2600), Handy (Lynx) | Stella 2014, ProSystem (7800), Handy, a5200, Atari800 |
| ColecoVision | Coleco, launched from the `smsplusgx_gg` folder | Gearcoleco |
| Home computers | UAE4All (Amiga), DOSBox, Bittboy-MSX, CrocoDS (CPC), Frodo2Go (C64), Speccy! (ZX Spectrum) | fMSX, blueMSX, Caprice32, Fuse, 81 (ZX81), BK, Mini vMac, QUASI88, Theodore, X1; no dedicated Amiga, DOSBox or C64 core found |
| Other handhelds and runtimes | Pokémon Mini, Vectrex, Game & Watch, PICO-8-labelled executable, Bittboy J2ME | PokeMini, VecX, Game & Watch, Retro8; no J2ME wrapper found |

The PICO-8 entry in V1 points to an ARM executable called `pico8.elf`; its
name alone does not establish its provenance or redistribution rights.
Beta 2's similarly named shortcut uses Retro8, not the official PICO-8
runtime. This is not a performance or ROM/BIOS compatibility matrix.

### Exact Beta 2 core IDs

The following IDs are the filenames without the `_libretro.so` suffix.
The count includes engines and games as well as emulators.

```text
2048 81 a5200 arduous atari800 bk bluemsx cannonball cap32 chailove
dinothawr ecwolf fceumm fmsx freechaf freeintv fuse gambatte gearboy
gearcoleco gearsystem genesisplusgx genesisplusgxwide gme gong gpsp gw
handy jaxe jumpnbump lowresnx lutro mame2000 mame2003 mame2003_plus
mednafen_pce_fast mednafen_wswan mgba minivmac mrboom numero nxengine o2em
pcsx_rearmed picodrive pocketcdg pokemini potator prboom prosystem quasi88
quicknes race reminiscence retro8 scummvm smsplus snes9x2002 snes9x2005
stella2014 theodore tic80 tyrquake uw8 vaporspec vecx vemulator wasm4 x1 xrick
```

## How to use this for Flip

- Try a small candidate first: standalone Gambatte is a useful GB/GBC
  comparison; PocketSNES is worth measuring against the SNES cores.
  Check source, exact license and dependencies before selecting either.
- Of the V1 menu targets, 17 are statically linked, 12 use
  `/lib/ld-uClibc.so.0`, and one is a script. Static linking does not imply
  compatibility with Flip's framebuffer, controls or audio. Do not copy
  old libraries into Flip's system or assume uClibc binaries run on musl.
- Compare on the original V90 with the same test content and settings:
  frame rate/audio, peak RAM, controls, persistence to DATA and clean return
  to Flip Launcher. Keep an emulator optional unless it offers a measurable
  benefit. Do not copy ROMs or proprietary BIOS files.
