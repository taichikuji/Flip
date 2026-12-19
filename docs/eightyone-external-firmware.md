# EightyOne with external firmware (development)

`./scripts/build-eightyone-from-source.sh NEW-OUTPUT-DIRECTORY` builds an ARMv5 musl
libretro core from the pinned EightyOne revision and the Flip patch. It extracts
neither ZX81 nor dK’tronics firmware into the build tree. It does not modify
the 70-core lab build, create an image, or authorize distribution.

With this core, use an 8192-byte `zx81.rom` in the selected RetroArch system
directory (normally `DATA/BIOS`). Missing, short and oversized files are
rejected before emulation starts. A 4096-byte `dkchr.rom` is optional;
without it the dK’tronics option falls back to ROM shadow. Use only firmware
you are entitled to use. The original boot-state snapshot is unchanged;
review its provenance and the exact corresponding source package before
adding this build to a public image. Smoke-test an actual tape on the V90.
