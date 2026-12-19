# Compact test image: component inventory

## Archived test artifact

The only compact image currently in `dist` is the prior private test image,
not an image built from current `main`.

- Raw image SHA-256: `104fcaec3887608a52f4a4224178e69b00179f86e7c45024a768238a6efbd774`
- Compressed image SHA-256: `13eaf15ab0268891eec03991247a3ce93481edac2a6674fd8980b045656ea25a`
- Raw size: 143,654,912 bytes. XZ size: 8,870,564 bytes.
- The image binary manifest has 62 entries. SYSTEM has 58 entries and BOOT
  has four entries including the pre-BOOT gap.
- This image predates the launcher history cleanup on current main
  (`d8509dd`). It is useful for inventory and earlier QEMU evidence, but
  it is not the v1 release image. Do not flash or approve it as the final
  candidate.
- Its XZ checksum is recorded in `dist/Flip-v90-candidate.img.xz.sha256`.
  The complete per-file inventory and hashes are
  `dist/Flip-v90-candidate.img.binaries`.

## Exact binary inventory and disposition

| Image component | Version / origin | License and source material |
| --- | --- | --- |
| BOOT SPL, U-Boot, boot script and V90 DTB | MiyooCFW 2.0 beta 2 musl release, hardware files pinned by `scripts/build.py`; DTB is patched for the Flip brightness table | U-Boot/SPL and kernel source, exact configuration, patch set and build instructions must accompany the image. Existing repository links and checksums identify inputs but do not deliver all corresponding sources as a release set. |
| Linux 5.15.141 V90 kernel and modules | MiyooCFW kernel commit `437e6d57f136f50678c2327cc9d6200b44df9a28`; Flip applies its checked patches and configuration | GPL-2.0-only kernel sources, exact .config, patches, compiler, commands, module source and notices are required. Repository source/build material exists, but the release source bundle and reproducible offline rebuild have not been assembled and checked against these exact bytes. |
| BusyBox | Debian armel BusyBox package SHA is pinned in `scripts/build.py` | GPL-2.0-or-later; `licenses/BUSYBOX-COPYRIGHT.txt` is included in SYSTEM. The exact Debian source package, patches and relink procedure are not in the Games source archive. |
| musl runtime and compiler support files | MiyooCFW beta 2 userspace plus Debian armel compatibility libraries | musl notice is in `licenses/musl-COPYRIGHT.txt`. A full exact source/build/relink collection for inherited runtime and compatibility files is not staged with this image. |
| Flip Launcher, Menu, Explorer, Editor, Storage, Music and helper | Flip sources at image build revision; source files are under `src/` and scripts | Flip-owned code currently has no repository-wide license declaration. This is a maintainer decision. Keep this decision separate from third-party licenses. After choosing, add the license text and confirm contributor rights before stable publication. |
| Terminal `st-sdl` | Miyoo st-sdl revision and Flip patch are pinned in the build inputs | Upstream license and attribution, patched source and build recipe must ship. `docs/RETROARCH.md` does not cover it. |
| RetroArch 1.16.0 | MiyooCFW beta 2 binary in this test image | GPL-3.0-or-later. Existing notices are `licenses/RetroArch-GPL-3.0.txt`, `RetroArch-components.txt`, `RetroArch.md`. The current `dist/Games-gpsp-inputs.tar.gz` is not RetroArch's full corresponding source. |
| Gambatte and Gearboy | MiyooCFW beta 2 cores in this image | Gambatte GPL-2.0 text is in `licenses/Gambatte-COPYING.txt`; Gearboy GPL-3.0-or-later and bundled LGPL audio components are covered by source-level notices in `licenses/RetroArch.md`. The image's matching core hashes are in its binary manifest. The core sources are staged by `scripts/games-sources.sh`, but no verified image-wide source set accompanies this candidate. |
| gpSP 4 MiB | Source build of gpSP revision `092c5144827ee3ac07a6af9276244221c303ca41`, Miyoo Buildroot recipe and pinned Bootlin SDK | GPL-2.0. Its license and build report are inside the candidate SYSTEM. `dist/Games-gpsp-inputs.tar.gz` is a Games-only source archive with SHA `522800960d9516dd3a2ca1c88f4b504ebef288e773d4fced2adbc3c1d2c57b25`. It does not include full SYSTEM sources. |
| ALSA, mpg123, SDL, zlib, tslib, fonts and other libraries | Mixed Debian armel packages and MiyooCFW build files; see the image manifest for exact shipped paths/hashes | Notices exist for ALSA and DejaVu, but there is no complete package/version/license/source/relink map for all shipped shared libraries and the decoder. |
| Games metadata, core info and presets | MiyooCFW metadata and Flip configuration | Core-info MIT notice exists. GBA filter/presets and other configuration provenance need explicit attribution where sourced. |
| ROMs, commercial firmware and BIOS | No ROM or proprietary BIOS is included | The user supplies original ROMs and BIOS files when a core requires them. Flip's factory folders and documentation do not grant rights to such data. |

## Build provenance

`./build.sh --candidate` used the pinned MiyooCFW Beta 2 image. The earlier
local run reused cached inputs. The Games archive covers only Games inputs.

## Tests already evidenced

The earlier compact image passed host checks, ARM926/QEMU first boot,
confirmation before P3 setup, second boot with active swap, clean shutdown
and DATA persistence. Earlier ARM926 tests cover FAT fixtures, storage
refusal, launcher flows, Games core loading, synthetic ROM-tail checks,
MTP protocol, Terminal PTY and two original IPK smoke tests. Those results
apply only where the corresponding bytes are unchanged. They do not test
the exact current-main release image.
