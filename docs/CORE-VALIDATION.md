# Bundle core validation

This document separates emulator defects from missing content and conditions
the user can resolve. Tests run on ARM926 QEMU with the packaged target libc
and where relevant the shipped RetroArch. Synthetic content does not prove
real games, sound continuity, physical controls or full format compatibility.

## Repaired defects

| Core | Reproduced failure | Repair |
| --- | --- | --- |
| FreeChaF | Dynamic loader could not resolve `string_to_lower`; rebuilding with undefined symbols forbidden also found `rtime_localtime`. | Link the missing pinned libretro-common string/time sources. |
| FreeIntv | Missing Executive BIOS followed by a crash; cartridge reader used a closed file stream. | Reject missing/wrong-sized firmware before loading content, check cartridge read errors before closing. |
| Jump 'n Bump | Empty/incomplete DAT reached the game loop even when game initialization failed. | Check archive directory bounds, propagate initialization failure. |
| Numero | Without a calculator ROM, closing the core attempted to save a nonexistent calculator state. | Guard ROM initialization, state operations and shutdown. |
| TyrQuake | Closing after failed PAK initialization tried to disconnect an uninitialized client. | Shut down the initialized client only after successful loading. |
| PrBoom | Empty/incomplete WAD or deinit without loaded content could crash. | Reject invalid header/directory bounds and guard game teardown. |
| EightyOne | Missing core option values could dereference an uninitialized option pointer. | Use the existing defaults and guard absent log/option values. |
| MAME 2000 | Incomplete 0.37b5 ROM set returned from its coroutine without indicating the failure to the frontend. | Mark a finished engine, reject the failed load and stop cleanly. Retain the original Miyoo 11,025 Hz mono / threshold defaults, hide three non-API audio globals that generated unsupported ARM REL32 relocations, and fix two sprite/character loop element counts. |

The three original optimization patches for MAME 2000, PrBoom and TyrQuake
are retained from the pinned [MiyooCFW Buildroot revision](https://github.com/MiyooCFW/buildroot/tree/fc489c06805c6e818c30a2e19664a2a6246d7f3e/package).
All seven newly rebuilt cores use the existing exact source revisions. EightyOne was already rebuilt. No cores are excluded by
these repairs.

## Permissible user-remediable requirements

A missing firmware or complete compatible content set is not a defect if
it is reported or handled without crashing. Supply only files you are
entitled to use.

| Core | User action |
| --- | --- |
| FreeIntv | Put `exec.bin` (8192 bytes) and `grom.bin` (2048 bytes) in `DATA/BIOS`. |
| FreeChaF | Its experimental HLE can run without BIOS; authentic `sl31253.bin` and `sl31254.bin` (or Channel F II `sl90025.bin` and `sl31254.bin`) improve compatibility. |
| Numero | Put one matching TI-83 calculator ROM (`ti83se.rom`, `ti83plus.rom`, or `ti83.rom`) in BIOS. Without one it shows the information screen and exits safely. |
| EightyOne, RACE, Cap32, Theodore, vecx | Supply the exact files in [external core firmware](external-core-firmware.md). |
| O2EM | Supply `o2rom.bin` (BIOS for the selected console). |
| Genesis Plus GX, Sega CD only | Supply the matching regional BIOS, e.g. `bios_CD_U.bin`. Cartridge games have no such requirement. |
| Gearcoleco | Supply the correct `colecovision.rom` before assessing gameplay. |
| MAME 2000 | Use a full 0.37b5 ROM set, not a 0.78/MAME 2003 set. |
| MAME 2003-Plus | Complete matching CPS2/Neo Geo sets, keys and BIOS as required. |
| Jump 'n Bump | Use a complete valid game DAT rather than an empty file. |
| TyrQuake | Supply the complete game PAK archive, including its required game data. |
| PrBoom | Supply valid compatible IWAD/content and the engine support file `prboom.wad` where required. |
| ECWolf | Supply compatible game data and the ECWolf system data file `ecwolf.pk3`. |
| Cannonball | Supply the matching OutRun Rev B set and a `.game` marker. |
| NXEngine | Supply the matching Cave Story game data and executable. |
| Dinothawr | Supply the game's separate content package. |
| Game & Watch | Supply a valid `.mgw` package with its entries, not a placeholder. |
| PocketCDG | Supply actual compatible content (graphics and legally available audio); the blank synthetic CDG is inconclusive. |
| BK | Supply the machine-specific BIOS and compatible disk/program; the synthetic binary did not prove execution. |

Lutro's failure in the minimal probe was an incomplete mock frontend (missing
performance callback), not an emulator defect: the shipped RetroArch
successfully ran the synthetic Lua program. A blank Vaporspec program halts
at its first instruction and exits normally; this is not a crash. mGBA's
synthetic GB/GBC images were rejected, while the GBA fixture ran; Gearboy
and Gambatte handle GB/GBC. This does not establish a valid GBC incompatibility.

## Repeatable checks

```sh
python3 tests/test_bundle_arm_load.py EXTRACTED-SYSTEM
python3 tests/test_core_rejections.py EXTRACTED-SYSTEM LIBRETRO-HEADER-DIR
```

The first verifies every selected core's dynamic load and libretro API.
The second exercises each concrete defect above with controlled negative
cases, plus successful synthetic FreeChaF and MAME 2000 launches and
Numero's no-BIOS exit. Unverified physical performance remains a separate
test, not a reason to delete a core.

### blueMSX

The restored pinned e21bf74 revision loads on ARM926 with the shipped libc.
A synthetic MSX cartridge with the BSD-licensed C-BIOS machine configuration
ran for 120 frames through the shipped RetroArch; missing machine files were
rejected with exit 1. The sample loader was checked with synthetic present,
missing, oversized and empty inputs. See [external firmware](external-core-firmware.md#bluemsx).
The user-provided samples, other MSX models and physical V90 performance
remain untested.

For the personal 70-core image only, XRick and REminiscence retain their exact
legacy binaries. Both identify successfully on ARM926. XRick rejects an invalid
ZIP; the legacy REminiscence 0.3.6 engine segfaults on a lone map without its PC
data. The Flip launcher now rejects missing startup assets before launching
RetroArch. The launcher check accepts complete PC layouts and the demo archive,
but is not a validator for corrupt or mismatched game files. Actual game data
and playability remain user-supplied/unverified.
