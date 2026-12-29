# Beta 2 musl • upstream source and license references

Each component retains its upstream license, copyright and notices. GPL,
LGPL, MPL and other terms apply according to their respective grants,
including corresponding source and relinking obligations where applicable.
These references identify the inputs and do not alter upstream rights.
No general rights to games, trademarks, BIOS or keys are granted.

This inventory describes the historical 70-core upstream comparison, not
the current public bundle. The [v1.0.0 manifest](../docs/release-audit/v1.0.0/Flip-v90-v1.0.0.img.binaries)
and [68-core selection](../scripts/bundle-cores.txt) are the reference
for Flip-only updates.

## Evidence

[Source pins](beta2-sources.tsv) give the core, SHA-256 of the downloaded
source archive, immutable revision URL and a primary evidence file. Join
by core with [the binary manifest](../scripts/beta2.tsv) for ELF and info
hashes, recipe name and revision. [Gitlinks](beta2-gitlinks.tsv) list the
21 direct submodule pins, URL and file consulted. A question mark means no
grant verified there. A header grant covers only that header. Top-level
archives omit gitlink contents. Fetch required submodules recursively before
building or supplying source. These are provenance checks against the
[recipes](https://github.com/MiyooCFW/buildroot/tree/fc489c06805c6e818c30a2e19664a2a6246d7f3e/package).
They do not prove which files the upstream linker included.

Run `python3 scripts/check-games-licenses.py` offline to check coverage.
Add `--fetch` to verify all source hashes and evidence paths. Add
`--root /path/to/restored/parity/SYSTEM` to verify embedded data against
the pinned ARM ELFs as well. Append core IDs to select a subset.
The online check reads archives in temporary storage and never writes
firmware files. It also checks the 70 selected .info hashes and MIT text
against libretro-core-info v1.16.0.3. The Buildroot GPL label for that
package conflicts with the actual COPYING file. Use the included MIT notice.

The byte checks compare complete files or byte arrays. Confirmed examples
include ZX81 (8192 bytes), CPC 464 (32768), Spectrum 48 (16384), Thomson
BASIC 128 (32768), Vectrex system (8192) and the explicitly open gpSP
replacement (16384). Empty DATA/BIOS does not remove any of these.
Absence from this list does not prove a binary contains no third-party data.

## Per-core upstream terms

|Core|Upstream terms and provenance|
|---|---|
|`2048`|COPYING is the Unlicense. The source also refers to Cairo LGPL 2.1 / MPL 1.1, Pixman and fonts.|
|`81`|GPLv3 code. The ELF contains bin/ROM/zx81.rom and dkchr.rom. See [Open81 source distribution](https://github.com/cheveron/open81) and the [external firmware build](../docs/eightyone-external-firmware.md).|
|`a5200`|GPLv2 text and GPLv2+ Atari800 headers.|
|`arduous`|GPLv3 with GPLv3 simavr.|
|`atari800`|GPLv2+ in atari800/src.|
|`bk`|Custom permission in COPYING requires copyright attribution. Credits: Eric A. Edwards and Leonid A. Broukhis (README.md and source headers).|
|`bluemsx`|license.txt maps BSD, GPL and freeware by file; includes V9938, Machines and Databases references.|
|`cannonball`|docs/license.txt bars sale and commercial use and requires notices/source for modifications. No OutRun chips.|
|`cap32`|GPLv2+ emulator. 464, 6128 and AMSDOS arrays are present.|
|`chailove`|COPYING is MIT, contrary to UNLICENSE in the recipe. Copyright Rob Loach.|
|`dinothawr`|Code forbids commercial use and requires source for modifications. Assets are CC BY-NC-SA 3.0 with attribution and share-alike on adaptations.|
|`ecwolf`|docs/copyright offers GPLv2+ or EULA for some code, BSD for others and MAME terms for src/mame.|
|`fceumm`|GPLv2 COPYING. Miyoo optimization patch.|
|`fmsx`|Fayzullin's custom terms require credit and separate commercial arrangements; LICENSE describes author contact for ports or changes.|
|`freechaf`|GPLv3+ by David Richardson; libretro-common at its gitlink.|
|`freeintv`|LICENSE grants GPLv2+, despite the v3 recipe.|
|`fuse`|GPLv3 port. fuse/roms/README.copyright permits certain Amstrad redistribution subject to sale and hardware restrictions. ELF includes 48.rom.|
|`gambatte`|README states GPLv2 without a later-version option.|
|`gearboy`|GPLv3+ libretro.cpp, despite UNLICENSE recipe. LGPL 2.1+ audio and MIT miniz. See RetroArch.md.|
|`gearcoleco`|GPLv3+ libretro.cpp in the Recalbox revision.|
|`gearsystem`|GPLv3+ libretro.cpp.|
|`genesisplusgx`|LICENSE.txt prohibits sales and commercial activity; it requires notices and source for changes. No CD firmware.|
|`genesisplusgxwide`|Same non-commercial and modified-source conditions in Wide LICENSE.txt.|
|`gme`|GPLv3 wrapper, despite UNLICENSE in Buildroot. deps/game-music-emu/license.txt is LGPL 2.1.|
|`gong`|GPLv3 COPYING.|
|`gpsp`|GPLv2 text. bios/README.md identifies embedded open_gba_bios.bin as a GPLv2 replacement.|
|`gw`|zlib with separate gwlua, gwrom, retroluxury and bzip2 notices.|
|`handy`|K. Wilkins zlib terms in lynx/license.txt.|
|`jaxe`|MIT by Kurtis Dinelle, contrary to UNLICENSE; libretro-common.|
|`jumpnbump`|README.md says GPLv2+, contrary to UNLICENSE; levels, sprites and sounds are separate assets.|
|`lowresnx`|Timo Kloss zlib license.|
|`lutro`|MIT wrapper; Lua, PhysFS, stb and codec notices in the tree.|
|`mame2000`|readme.txt forbids sale, restricts ROM-related distribution and sets conditions for derivatives.|
|`mame2003`|Classic 0.78 terms in LICENSE.md: non-commercial, derivative, attribution and ROM distribution restrictions.|
|`mame2003_plus`|LICENSE.md retains 0.78 non-commercial terms. No board sets, keys or BIOS.|
|`mednafen_pce_fast`|COPYING and GPLv2+ PCE headers contradict UNLICENSE. libchdr, LZMA and Tremor.|
|`mednafen_wswan`|GPLv2 COPYING contradicts UNLICENSE.|
|`mgba`|MPL 2.0 plus LGPL blip-buf and BSD inih per README.|
|`minivmac`|minivmac/COPYING.txt and source refer to GPLv2, not the recipe's GPLv1.|
|`mrboom`|MIT port, BSD IBXM, libretro-common; converted game, original graphics and music are distinct assets.|
|`numero`|GPLv2 LICENSE, contrary to UNLICENSE; Wabbitemu components.|
|`nxengine`|nxengine/LICENSE is GPLv3. Cave Story executable and game files are separate.|
|`o2em`|Artistic 2.0; sections 4 and 6 describe source/distribution terms.|
|`pcsx_rearmed`|GPLv2 COPYING; selected GPU, libchdr and two Miyoo patches. No Sony firmware.|
|`picodrive`|COPYING bars commercial activity and requires complete source for changes. Cyclone, libchdr and emu2413.|
|`pocketcdg`|MIT wrapper; Makefile.common includes libmad/*.c under GPLv2+.|
|`pokemini`|GPLv3+ by JustBurn; boot replacement source.|
|`potator`|Unlicense dedication in LICENSE.|
|`prboom`|GPLv2 COPYING; optimization patch. No IWAD or other game content in the package.|
|`prosystem`|GPLv2+ core headers and zlib bupboop/License.txt.|
|`quasi88`|BSD-3-Clause wrapper. Makefile includes snddrv with non-commercial MAME terms in src/snddrv/license.txt.|
|`quicknes`|GPLv2 LICENSE and LGPL 2.1+ nes_emu/Nes_Emu.cpp.|
|`race`|GPL emulator code; ELF includes the post-boot koyote.bin RAM dump. See [binary inventory](../docs/TIER1-REDISTRIBUTION.md#embedded-data-found-in-the-laboratory-image).|
|`reminiscence`|Gregory Montoir's src/game.cpp has no identified grant in the archived file; libmodplug COPYING covers the dependency.|
|`retro8`|GPLv3 LICENSE in Recalbox snapshot; Lexaloffle runtime and cartridges are separate.|
|`scummvm`|GPLv2 plus COPYRIGHT, COPYING.BSD, COPYING.LGPL, COPYING.FREEFONT and COPYING.OFL.|
|`smsplus`|README says GPLv2+ with BSD Z80 and GPL YM. docs/license and source/ntsc/license.txt apply rather than the UNLICENSE recipe label.|
|`snes9x2002`|src/copyright.h specifies personal and non-commercial use and notice retention. Commercial use requires permission.|
|`snes9x2005`|copyright combines legacy Snes9x restrictions, GPL and permissive components.|
|`stella2014`|stella/license.txt contains GPLv2.|
|`theodore`|GPLv3 code. Both BASIC memo7 arrays are in the ELF.|
|`tic80`|MIT wrapper and MIT nesbox core.|
|`tyrquake`|GPLv2 LICENSE.txt; optimization patch.|
|`uw8`|Unlicense plus MIT wasm3.|
|`vaporspec`|LICENSE.md grants MIT, despite UNLICENSE in the recipe. Will Smith and libretro-common notices.|
|`vecx`|GPLv3 license for code. bios/system.bin is embedded.|
|`vemulator`|GPLv3+ audio.cpp and GPLv3 COPYING contradict UNLICENSE.|
|`wasm4`|ISC plus MIT wasm3 and minifb, ISC cubeb where linked.|
|`x1`|BSD-3-Clause LICENSE mentions c86ctl; X Millennium and font table are separate components.|
|`xrick`|README says “in the spirit” of GPL and disclaims ownership of game assets.|
