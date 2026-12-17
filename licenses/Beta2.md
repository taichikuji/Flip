# Beta 2 musl • distribution decisions for Flip

**Do not publish the 70-core image, even for free.** Several libraries
contain firmware or game data, some legacy licenses restrict sales and
some grants are missing. An unmodified binary and a free download do not
resolve those issues. Keep that image for private comparison. For a public
candidate retain RetroArch and Gearboy only, subject to the source delivery
steps in [RetroArch.md](RetroArch.md). No other core is approved for the
default package by this review. A failed runtime test does not change rights.

## How to read the decisions

* **Source** means a redistribution route exists under copyleft. Preserve
  authors, notices, warranty disclaimers and license texts. Mark changes and
  dates. For downloadable binaries supply the exact corresponding source
  with build and install scripts, patches and required dependencies alongside
  the download. For GPLv3 include installation information where required.
  LGPL components need the applicable relinking rights and materials. MPL
  requires the covered file sources and information on obtaining them.
* **Notice** means the primary grant permits distribution subject to the
  listed notices and dependencies. Keep MIT/ISC/BSD copyright, conditions
  and disclaimers. Respect BSD non-endorsement clauses. Preserve zlib
  source notices, mark alterations and do not misrepresent origin. The
  Unlicense covers only the work dedicated by its authors.
* **Restricted** means do not include in a generally redistributable image.
  Non-commercial use, a separate grant or replacement components may permit
  narrower uses. **Hold** means rights or compatibility remain unresolved.
  Neither category is a conclusion that private use is forbidden.

GPL version numbers without a plus identify the text found. Check the
individual grants before electing a later version. In particular a GPLv2-only
work cannot be relicensed as GPLv3. Do not assume either that every plugin
is a derivative work or that dynamic loading cures incompatibility. If a
combination would form one work, resolve conflicting terms or omit it.
Shipping separate programs on one card does not by itself relicense them.
No license here grants general rights to games, trademarks, BIOS or keys.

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

## Per-core findings

|Core|Decision|Primary terms and required action beyond the rules above|
|---|---|---|
|`2048`|Hold|COPYING is the Unlicense. Check which Cairo LGPL 2.1 / MPL 1.1, Pixman and font assets actually ship before treating the game as public domain.|
|`81`|Hold|GPLv3 code. The ELF contains bin/ROM/zx81.rom and dkchr.rom. Require rights for the machine and character ROMs or use an external-file build.|
|`a5200`|Source|GPLv2 text and GPLv2+ Atari800 headers. Supply the emulator tree. Exclude third-party 5200 firmware.|
|`arduous`|Source|GPLv3 with GPLv3 simavr. Include the pinned simulator, not just the wrapper.|
|`atari800`|Source|GPLv2+ in atari800/src. Supply the port and machine code sources. Do not add system ROMs.|
|`bk`|Notice|Custom permission in COPYING requires copyright attribution. Preserve Eric A. Edwards and Leonid A. Broukhis credits from README.md and source headers.|
|`bluemsx`|Hold|license.txt maps BSD, GPL and freeware by file. Resolve V9938 and other freeware grants. Do not assume Machines and Databases are licensed with the core.|
|`cannonball`|Restricted|docs/license.txt bars sale and commercial use. Retain the full notice and supply complete source for modifications. No OutRun chips.|
|`cap32`|Hold|GPLv2+ emulator. 464, 6128 and AMSDOS arrays are present. Resolve Amstrad and separate data rights or rebuild without embedded images.|
|`chailove`|Notice|COPYING is MIT, contrary to UNLICENSE in the recipe. Preserve Rob Loach's notice and check linked scripting and SDL components.|
|`dinothawr`|Restricted|Code forbids commercial use and requires source for modifications. Assets are CC BY-NC-SA 3.0 with attribution and share-alike on adaptations. Keep the fixture separate.|
|`ecwolf`|Restricted|docs/copyright offers GPLv2+ or EULA for some code, BSD for others and MAME terms for src/mame. Establish the exact sound build and dependency grants before inclusion.|
|`fceumm`|Source|GPLv2 Copying. Include mapper sources and the Miyoo optimization patch. Exclude optional disk firmware.|
|`fmsx`|Restricted|Fayzullin's custom terms require credit and separate commercial arrangements. Contact the author for ports or changes as directed by LICENSE.|
|`freechaf`|Source|GPLv3+ by David Richardson. Include libretro-common at its gitlink. HLE gives no right to ship Channel F images.|
|`freeintv`|Source|LICENSE grants GPLv2+, despite the v3 recipe. Exclude exec.bin, grom.bin and unrelated open-content samples.|
|`fuse`|Hold|GPLv3 port. fuse/roms/README.copyright permits certain Amstrad redistribution subject to sale and hardware restrictions. Check Timex, Lancaster and SE terms separately. The ELF includes 48.rom.|
|`gambatte`|Hold|README states GPLv2 without a later-version option. Resolve any combined-work conflict with the GPLv3 frontend or distribute separately where permitted.|
|`gearboy`|Source|GPLv3+ libretro.cpp overrides the erroneous UNLICENSE label. Include LGPL 2.1+ audio and MIT miniz notices and relinking materials. See RetroArch.md.|
|`gearcoleco`|Source|GPLv3+ libretro.cpp in the Recalbox revision. Retain dependency notices. Exclude Coleco firmware.|
|`gearsystem`|Source|GPLv3+ libretro.cpp. Include the precise audio and archive library sources and notices used by the build.|
|`genesisplusgx`|Restricted|LICENSE.txt prohibits sales and commercial activity. Retain notices and supply complete source for changes. No CD firmware.|
|`genesisplusgxwide`|Restricted|Wide retains the same non-commercial and modified-source conditions in its own LICENSE.txt.|
|`gme`|Source|GPLv3 wrapper, despite UNLICENSE in Buildroot. deps/game-music-emu/license.txt is LGPL 2.1. Supply both and enable relinking.|
|`gong`|Source|GPLv3 COPYING. Retain all source for the built-in game and verify any associated artwork.|
|`gpsp`|Source|GPLv2 text. bios/README.md identifies the embedded open_gba_bios.bin as a GPLv2 replacement. Include its assembly, C sources and Makefile. Do not substitute Nintendo firmware.|
|`gw`|Notice|zlib with separate gwlua, gwrom, retroluxury and bzip2 notices. The grant does not cover third-party handheld simulations.|
|`handy`|Notice|K. Wilkins zlib terms in lynx/license.txt. Keep source notices and separate Lynx firmware.|
|`jaxe`|Notice|MIT by Kurtis Dinelle, contrary to UNLICENSE. Include libretro-common notices.|
|`jumpnbump`|Source|README.md says GPLv2+, contrary to UNLICENSE. Treat levels, sprites and sounds as separate assets until verified.|
|`lowresnx`|Notice|Timo Kloss zlib license. Preserve altered-source labels and distinguish documentation terms from runtime code.|
|`lutro`|Notice|MIT wrapper. Preserve applicable Lua, PhysFS, stb and codec notices. Inspect the built configuration before distributing.|
|`mame2000`|Restricted|readme.txt forbids sale, restricts ROM-related distribution and sets conditions for derivatives. Individual CPU files can differ.|
|`mame2003`|Restricted|Classic 0.78 terms in LICENSE.md. No sale. Follow derivative, attribution and ROM distribution restrictions.|
|`mame2003_plus`|Restricted|LICENSE.md retains 0.78 non-commercial terms. Review backports individually. No board sets, keys or BIOS.|
|`mednafen_pce_fast`|Source|COPYING and GPLv2+ PCE headers contradict UNLICENSE. Include libchdr, LZMA and Tremor notices. No system card.|
|`mednafen_wswan`|Source|GPLv2 COPYING contradicts UNLICENSE. Supply the WonderSwan port and dependencies.|
|`mgba`|Source|MPL 2.0 plus LGPL blip-buf and BSD inih per README. Preserve file notices, offer covered sources and handle relinking.|
|`minivmac`|Hold|minivmac/COPYING.txt and source refer to GPLv2, not the recipe's GPLv1. Check version compatibility and keep Macintosh ROMs out.|
|`mrboom`|Hold|MIT port, BSD IBXM, libretro-common. Verify rights to the converted game, original graphics and music separately.|
|`numero`|Source|GPLv2 LICENSE, contrary to UNLICENSE. Verify Wabbitemu components. No TI ROMs.|
|`nxengine`|Source|nxengine/LICENSE is GPLv3. Retain third-party notices. The engine does not grant rights to the Cave Story executable or game files.|
|`o2em`|Source|Artistic 2.0. Provide standard source or satisfy section 6 for a modified compiled version, including the applicable section 4 route. Exclude Odyssey BIOS.|
|`pcsx_rearmed`|Source|GPLv2 COPYING. Supply selected GPU, libchdr and both Miyoo patches. Check whether frontend/libpicofe is linked. No Sony firmware.|
|`picodrive`|Restricted|COPYING bars commercial activity and requires complete source for changes. Audit Cyclone, libchdr, emu2413 and selected submodules.|
|`pocketcdg`|Source|MIT wrapper, but Makefile.common includes libmad/*.c under GPLv2+. Treat the binary as copyleft and supply decoder source.|
|`pokemini`|Source|GPLv3+ by JustBurn. Supply emulator and applicable boot replacement source, not vendor firmware.|
|`potator`|Notice|Unlicense dedication in LICENSE. Preserve third-party file notices and verify any bundled sound or display assets.|
|`prboom`|Source|GPLv2 COPYING. Supply engine and optimization patch. No IWAD or other game content in the package.|
|`prosystem`|Source|GPLv2+ core headers and zlib bupboop/License.txt. Preserve both grants. Exclude Atari firmware.|
|`quasi88`|Restricted|BSD-3-Clause wrapper. The Makefile includes snddrv with non-commercial MAME terms in src/snddrv/license.txt. BSD alone is insufficient.|
|`quicknes`|Source|GPLv2 LICENSE and LGPL 2.1+ nes_emu/Nes_Emu.cpp coexist. Supply the whole source and allow relinking. The metadata describes only part of the tree.|
|`race`|Source|GPLv2 license.txt. Include the emulator sources and preserve original contributors' notices.|
|`reminiscence`|Hold|No clear grant found for Gregory Montoir's src/game.cpp in this archive. libmodplug COPYING covers the dependency. Obtain the engine grant separately.|
|`retro8`|Source|GPLv3 LICENSE in the Recalbox snapshot. No Lexaloffle runtime or cartridge rights follow from it.|
|`scummvm`|Source|GPLv2 plus COPYRIGHT, COPYING.BSD, COPYING.LGPL, COPYING.FREEFONT and COPYING.OFL as applicable. Include selected engines and font notices. Exclude game data.|
|`smsplus`|Source|README says GPLv2+ with BSD Z80 and GPL YM. Preserve docs/license and source/ntsc/license.txt. Disregard UNLICENSE in the recipe.|
|`snes9x2002`|Restricted|src/copyright.h specifies personal and non-commercial use and notice retention. Commercial use requires permission.|
|`snes9x2005`|Restricted|copyright combines legacy Snes9x restrictions, GPL and permissive components. Resolve compatibility and author permissions before redistribution.|
|`stella2014`|Source|stella/license.txt contains GPLv2. Supply the Atari emulator and wrapper sources.|
|`theodore`|Hold|GPLv3 code. Both BASIC memo7 arrays are in the ELF. Establish Thomson data rights or externalize before distribution.|
|`tic80`|Hold|MIT wrapper and MIT nesbox core. Fetch the exact core gitlink and audit its nested language, font and demo assets.|
|`tyrquake`|Source|GPLv2 LICENSE.txt. Include the optimization patch. Exclude Quake PAKs and other proprietary game data.|
|`uw8`|Notice|Unlicense plus MIT wasm3. Retain the interpreter notice.|
|`vaporspec`|Notice|LICENSE.md grants MIT, despite UNLICENSE in the recipe. Retain Will Smith's and libretro-common notices.|
|`vecx`|Hold|GPLv3 license for code. bios/system.bin is embedded. Obtain a grant for the Vectrex system data or remove it.|
|`vemulator`|Source|GPLv3+ audio.cpp and GPLv3 COPYING contradict UNLICENSE. Include all VMU implementation sources.|
|`wasm4`|Notice|ISC plus MIT wasm3 and minifb, ISC cubeb where linked. No rights to site/static/carts inferred.|
|`x1`|Hold|BSD-3-Clause LICENSE mentions c86ctl. Establish scope for X Millennium and the font table before treating the whole library as BSD.|
|`xrick`|Hold|README says “in the spirit” of GPL and disclaims ownership of game assets. Require explicit engine and asset rights despite the GPL recipe.|
