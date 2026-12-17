# Flip Games · source and distribution notices

Unmodified ARM musl binaries from [MiyooCFW Beta 2](https://github.com/TriForceX/MiyooCFW/releases/tag/2.0.0-beta-2).
[Buildroot fc489c06](https://github.com/MiyooCFW/buildroot/tree/fc489c06805c6e818c30a2e19664a2a6246d7f3e/package)
contains the package recipes and frontend patches. See Flip build.sh and scripts/build.py for archive and individual SHA-256 checks.

* [RetroArch 1.16.0](https://github.com/libretro/RetroArch/tree/35e140ae0840b702a166ab5f1e35be32d065d6b5), GPLv3 or later. Copyright Hans-Kristian Arntzen, Daniel De Matteis, Michael Lelli, Jean-André Santoni, Brad Parker and contributors. Retain all bundled dependency notices.
* [Gearboy 3.4.1](https://github.com/drhelius/Gearboy/tree/49438e4f90de9203615aeba2a0ef6362fe8144d9), GPLv3 or later per source headers and LICENSE, despite the Buildroot UNLICENSE field. Copyright 2012 Ignacio Sanchez, 2017 Andrés Suárez and Brad Parker, and contributors. Includes audio components copyright 2003–2007 Shay Green under LGPLv2.1 or later.

Both are supplied without warranty. See RetroArch-GPL-3.0.txt for both programs and alsa-lib-LGPL-2.1.txt for the LGPL text.
Before redistributing the image, provide equivalent free access alongside it to complete corresponding source for both binaries including the exact patched trees, build configuration, scripts and required dependencies. Preserve copyright, licenses and warranty notices, identify changes and dates, allow rebuilding and relinking the LGPL components and supply installation information where required. Verify source availability and matching builds before publication. Links alone are not a source bundle. Also satisfy Flip's existing SDL, ALSA, kernel and other upstream obligations. No rights to games or firmware are granted.

## Components and source delivery

The notices in RetroArch-components.txt accompany the GPL and LGPL texts.
Gearboy compiles Shay Green's audio sources into the core and includes miniz
from Cartridge.cpp. Keep the LGPL 2.1+ notices, permit modifications for
personal use and reverse engineering for debugging them, and deliver the
buildable application source or the objects needed to relink with modified
audio code. The MIT grant on libretro.h covers the header alone. Retain
the miniz, libretro-common, IBXM, yxml and CHD notices, including the BSD
non-endorsement clauses. The frontend is the upstream Miyoo build. Its
five packaging patches change staging, video defaults, input and latency.
Flip changes the launch environment and configuration, not either ELF.

For a downloadable release, offer the matching source at the same place
at no extra charge (GPLv3 §6(d)). Include the exact Flip revision, both
upstream trees, the Buildroot revision above, patches, effective configuration
and scripts for compiling, installing and modifying the programs. Include
any required dependency sources and installation information. Preserve
upstream notices, mark changes and dates, and test the published files
from an empty directory. scripts/games-sources.sh stages the default Games
inputs. It cannot certify the build history of a precompiled release or
complete the obligations of the rest of SYSTEM.

The optional 70-core comparison image is private. Beta2.md in that image
records the individual terms and embedded data. libretro-core-info 1.16.0.3
uses MIT despite the GPL label in the package recipe. Its grant applies to
the metadata, not to the programs it describes.
