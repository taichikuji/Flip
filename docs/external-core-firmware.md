# Optional emulators requiring external firmware

The bundle preserves the original emulator revisions, options and file formats.
Firmware and boot-state files are supplied by the user, not by Flip.
Copy only files you are entitled to use into the RetroArch system directory
(normally `DATA/BIOS`). All paths below are relative to that directory.

| Core | Required files | Bytes |
| --- | --- | ---: |
| vecx | `vectrex.bin` | 8192 |
| RACE | `koyote.bin` (original boot RAM snapshot, HLE BIOS unchanged) | 12288 |
| EightyOne | `zx81.rom` | 8192 |
| EightyOne | `zx81_16k.z81` (exact boot snapshot) | 905 |
| EightyOne | `dkchr.rom` (optional alternate character ROM) | 4096 |

The exact EightyOne snapshot has SHA-1
`5fe5ad03ff4844dcd40b25623d2ac9eb5a3d2a4c`; other snapshots are not
accepted by the original fixed-input parser. The other cores do not
provide missing firmware or silently substitute another emulator.

Cap32 retains its CPC 464/664/6128/Plus firmware selection, CP/M startup
snapshot and keyboard/character set patches. Provide the original
eight matching parts in `DATA/BIOS/cap32/`:

| File | Bytes |
| --- | ---: |
| OS_BASIC10.bin | 32768 |
| OS_BASIC11.bin | 32768 |
| OS_6128P.bin | 65580 |
| AMSDOS.bin | 16384 |
| CPM.bin | 2048 |
| CPM_SYS.bin | 10240 |
| cpc_keytrans.bin | 480 |
| cpc_charset.bin | 4096 |

Theodore retains its original model and cartridge selections and emulator
patches. Provide the 18 matching ROM parts in `DATA/BIOS/theodore/`:

| File | Bytes |
| --- | ---: |
| basic_128_memo7_rom.bin | 32768 |
| basic_1_memo7_rom.bin | 16384 |
| mo5_v2_basic_rom.bin | 12288 |
| mo5_v2_monitor_rom.bin | 4096 |
| cd90_640_rom.bin | 1984 |
| mo6_v3_basic1_rom.bin | 32768 |
| mo6_v3_basic128_rom.bin | 32768 |
| pc128_basic1_rom.bin | 32768 |
| pc128_basic128_rom.bin | 32768 |
| to7_monitor_rom.bin | 6144 |
| to770_monitor_rom.bin | 6144 |
| to8_basic_rom.bin | 65536 |
| to8_monitor_rom.bin | 16384 |
| to8d_monitor_rom.bin | 16384 |
| to9_basic_rom.bin | 131072 |
| to9_monitor_rom.bin | 8192 |
| to9p_basic_rom.bin | 65536 |
| to9p_monitor_rom.bin | 16384 |

Cap32 and Theodore validate exact lengths and checksums from the pinned
source revision, because their existing firmware patches assume specific
data and offsets. All matching parts are required before the core initializes,
even if only one model is used. Missing or wrong firmware is rejected;
other selected emulators are unaffected.

These builds have passed host initialization smoke tests and ARMv5
cross-compilation; actual gameplay, audio, saves and speed on the V90
still need hardware validation. No firmware or boot snapshot from these five cores is shipped.

## blueMSX

Use the upstream `Machines` and `Databases` directory layout under `DATA/BIOS`
with firmware you may use (for example the BSD-licensed C-BIOS). The V9938
command engine explicitly permits distribution as part of an MSX emulator;
its original notice is included. The original MSX cartridge mapper code is
preserved; optional user-provided unsigned 8-bit PCM samples at 11025 Hz for
Playball and Nettou Yakyuu go under `DATA/BIOS/blueMSX/playball/` (hexadecimal
filenames `0.raw` through `e.raw`, index 5 reuses 0) and
`DATA/BIOS/blueMSX/nettou/` (`0.raw` through `f.raw`). Missing samples are silent.
Konami Keyboard Master requires its separate 16 KiB `<cartridge>_voice.rom`
next to the cartridge, as already supported by upstream. No manufacturer ROM
or recorded cartridge samples are shipped in Flip.
