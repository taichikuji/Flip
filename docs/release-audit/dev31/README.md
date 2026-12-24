# Flip v0.0.1-dev.31 test candidates

Both images are private tests for the original Powkiddy V90. This directory
contains evidence only. Neither image passed the redistribution checks.

Build revision [916ff6b](https://github.com/taichikuji/Flip/commit/916ff6b61836138ea9cc6cc4c0754427d6e5fb0f)
includes 12 commits since dev30. Settings uses six 28-pixel rows, lists
scroll one row at a time and Explorer reuses visible rows. Routine startup
checkpoints stay in RAM. The welcome marker and failure reports still use BOOT.

| Profile | XZ bytes | Binary manifest | Core and license inventory | Regular files |
| --- | ---: | --- | --- | --- |
| Compact | 8,871,348 | [62 entries](Flip-v90-dev31-compact.img.binaries) | [3 cores](compact-cores.tsv) | [Files](compact-files.tsv) |
| Full | 57,804,832 | [129 entries](Flip-v90-dev31-full.img.binaries) | [70 cores](full-cores.tsv) | [Files](full-files.tsv) |

Use [SHA256SUMS](SHA256SUMS) to identify the tested XZ files. Both expand to
137 MiB before setup. See [BUILD.md](../../BUILD.md) for the candidate and
bundle recipes. The two builds shared the freshly built kernel and verified
tools. The full recipe reads three pinned cores and notices from dev28.
Dev30 served only as a control. All 70 cores and their metadata matched
dev30. The compact profile keeps Gambatte, Gearboy and source-built gpSP.
Its 62 manifest entries also match the full profile.

## Verification

The host suite and both image checks passed. ARM926 user-mode tests covered
menus, storage, saves, recovery, Terminal and MTP transfers of 5,243,007
bytes over simulated endpoints. The launcher and helper error tests used
test builds with substituted paths and devices.

Both XZ files passed three boot cycles on 32 MiB QEMU VersatilePB with the
lab kernel. Setup required confirmation before initializing 256 MiB swap
and DATA. An Explorer file survived two shutdowns. Settings captures matched
across profiles, including Off, On and scrolling to Restart and Shut down.
Removing the ROM returned to Home and disabled Auto-start.

[Boot samples](boot.tsv) are in seconds. Each median below uses three runs
from a mark in flip-init. The control is the [dev30 full image](../dev30-full/).
Timing used disposable copies with unchanged application binaries, simulated
panel success and dummy audio nodes. Guest uptime marks went to UART.
Home detection sampled the framebuffer via QMP. The game probe timed the
first nonuniform SDL flip with a synthetic 16 MiB GBA ROM and dummy video.
No Home frame was observed on direct boot. Sampling can miss a brief flash.

| Destination | dev30 | dev31 full | dev31 compact |
| --- | ---: | ---: | ---: |
| Home | 2.688 | 1.087 | 0.924 |
| gpSP video | 11.224 | 9.642 | 8.412 |

These measurements exclude the bootloader and kernel. The common startup
stage improved. Emulator load times varied. On the V90, check the logo
transition, Auto-start appearance and controls, Emerald gameplay and saves
after restart, audio, physical USB transfers and safe power-off.

## Publication blockers

The [current review](../../../licenses/Beta2.md) flags 15 Hold and 13
Restricted entries in full, including embedded firmware and the RACE
post-boot dump. Compact still flags Gambatte for GPLv2 compatibility with
the GPLv3 frontend. The gpSP BIOS matches the pinned open replacement.

Both profiles still need the corresponding sources and notices for imported
binaries, LGPL relinking materials and a confirmed license for Flip-owned
code. See the [source review](../dev30-full/DEV30-FULL-LICENSING.md) and
[distribution instructions](../../../licenses/RetroArch.md). Any change
to the image requires a new hash and hardware validation.
