# EightyOne with external firmware

The bundle includes the ARMv5 musl libretro core built from the pinned
EightyOne revision and Flip's firmware-loading patches. To build it
independently, run `./scripts/build-eightyone-from-source.sh NEW-OUTPUT-DIRECTORY`.
The original ROMs and boot snapshots are not included.

See [external core firmware](external-core-firmware.md) for the exact
required files. A separate 4096-byte `dkchr.rom` is optional; without it
the dK’tronics option falls back to ROM shadow. The original boot-state
parser accepts only the exact pinned local snapshot. Test actual tape
loading and rendering on the V90 before a stable release.
