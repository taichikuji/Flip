# Flip v1 candidate: exact-binary and source audit

## Candidate artifact under review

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

| Image component | Version / origin | License and source material | Disposition |
| --- | --- | --- | --- |
| BOOT SPL, U-Boot, boot script and V90 DTB | MiyooCFW 2.0 beta 2 musl release, hardware files pinned by `scripts/build.py`; DTB is patched for the Flip brightness table | U-Boot/SPL and kernel source, exact configuration, patch set and build instructions must accompany the image. Existing repository links and checksums identify inputs but do not deliver all corresponding sources as a release set. | Keep the matched boot chain. Include its complete corresponding source and notices with the image. |
| Linux 5.15.141 V90 kernel and modules | MiyooCFW kernel commit `437e6d57f136f50678c2327cc9d6200b44df9a28`; Flip applies its checked patches and configuration | GPL-2.0-only kernel sources, exact .config, patches, compiler, commands, module source and notices are required. Repository source/build material exists, but the release source bundle and reproducible offline rebuild have not been assembled and checked against these exact bytes. | Keep only with matching modules and the complete source/build set. |
| BusyBox | Debian armel BusyBox package SHA is pinned in `scripts/build.py` | GPL-2.0-or-later; `licenses/BUSYBOX-COPYRIGHT.txt` is included in SYSTEM. The exact Debian source package, patches and relink procedure are not in the Games source archive. | Include corresponding source and build instructions. |
| musl runtime and compiler support files | MiyooCFW beta 2 userspace plus Debian armel compatibility libraries | musl notice is in `licenses/musl-COPYRIGHT.txt`. A full exact source/build/relink collection for inherited runtime and compatibility files is not staged with this image. | Inventory every shipped library, identify package/version/license and provide corresponding source or valid source offer and relink steps. |
| Flip Launcher, Menu, Explorer, Editor, Storage, Music and helper | Flip sources at image build revision; source files are under `src/` and scripts | Flip-owned code currently has no repository-wide license declaration. This is a maintainer decision. Keep this decision separate from third-party licenses. After choosing, add the license text and confirm contributor rights before stable publication. | **Maintainer decision required.** |
| Terminal `st-sdl` | Miyoo st-sdl revision and Flip patch are pinned in the build inputs | Upstream license and attribution, patched source and build recipe must ship. `docs/RETROARCH.md` does not cover it. | Include its complete matching source, license and patch/build instructions in the offline source set. |
| RetroArch 1.16.0 | MiyooCFW beta 2 binary in this test image | GPL-3.0-or-later. Existing notices are `licenses/RetroArch-GPL-3.0.txt`, `RetroArch-components.txt`, `RetroArch.md`. The current `dist/Games-gpsp-inputs.tar.gz` is not RetroArch's full corresponding source. | Ship matching patched RetroArch source and build/relink instructions, plus all dependency source/notices. |
| Gambatte and Gearboy | MiyooCFW beta 2 cores in this image | Gambatte GPL-2.0 text is in `licenses/Gambatte-COPYING.txt`; Gearboy GPL-3.0-or-later and bundled LGPL audio components are covered by source-level notices in `licenses/RetroArch.md`. The image's matching core hashes are in its binary manifest. The core sources are staged by `scripts/games-sources.sh`, but no verified image-wide source set accompanies this candidate. | Retain GB/GBC support after matching source, notices and rebuild evidence are packaged. |
| gpSP 4 MiB | Source build of gpSP revision `092c5144827ee3ac07a6af9276244221c303ca41`, Miyoo Buildroot recipe and pinned Bootlin SDK | GPL-2.0. Its license and build report are inside the candidate SYSTEM. `dist/Games-gpsp-inputs.tar.gz` is a Games-only source archive with SHA `522800960d9516dd3a2ca1c88f4b504ebef288e773d4fced2adbc3c1d2c57b25`. It does not include full SYSTEM sources. | GBA remains optional and unverified on hardware. Exclude gpSP from the public v1 image unless the exact image passes the physical GBA acceptance and its sources are included. |
| ALSA, mpg123, SDL, zlib, tslib, fonts and other libraries | Mixed Debian armel packages and MiyooCFW build files; see the image manifest for exact shipped paths/hashes | Notices exist for ALSA and DejaVu, but there is no complete package/version/license/source/relink map for all shipped shared libraries and the decoder. | Complete a path-to-package inventory and matching offline source/relink set. |
| Games metadata, core info and presets | MiyooCFW metadata and Flip configuration | Core-info MIT notice exists. GBA filter/presets and other configuration provenance need explicit attribution where sourced. | Keep product settings only after documenting provenance. |
| ROMs, commercial firmware and BIOS | No ROM or proprietary BIOS is included | The user supplies original ROMs and BIOS files when a core requires them. Flip's factory folders and documentation do not grant rights to such data. | Keep out of the image and source bundle. |

## Offline build and release evidence

`./build.sh --candidate` currently fetches the MiyooCFW beta 2 release ZIP.
That means the checked-in command is not yet a standalone offline rebuild
from an image or a complete vendored input set. A prior local build reused a
cached copy, which is not a reproducible release process. The candidate must
be rebuilt from pinned source archives and exact build inputs available
offline, then its boot files, SYSTEM files and licenses must be inspected
against the final binary manifest. Do not use a prerelease download as the
release build dependency.

A Games-only source archive does not satisfy source obligations for BOOT,
kernel, BusyBox, musl, RetroArch, Music, terminal or shared libraries. For
each shipped executable and shared object, retain corresponding source,
patches, build configuration, commands, required dependencies, notices and
relink instructions as applicable. Verify hashes against the exact release
image. Keep this source collection offline beside the single image for the
maintainer review, even if it is not another file users need to flash.

## Tests already evidenced

The earlier compact image passed host checks, ARM926/QEMU first boot,
confirmation before P3 setup, second boot with active swap, clean shutdown
and DATA persistence. Earlier ARM926 tests cover FAT fixtures, storage
refusal, launcher flows, Games core loading, synthetic ROM-tail checks,
MTP protocol, Terminal PTY and two original IPK smoke tests. Those results
apply only where the corresponding bytes are unchanged. They do not test
the exact current-main release image.

## Required physical V90 acceptance

- Cold boot the exact candidate from a freshly imaged card; check welcome,
  DATA confirmation, progress and safe power-cycle prompt.
- Verify controls, LCD, brightness, system and game audio, headphones,
  screen-off Music, sleep/closed-lid behavior and physical shutdown.
- Test GB/GBC with a user-supplied legal ROM and save/reload.
- If gpSP remains, test a user-supplied legal GBA ROM, motion, audio, exit
  and SRAM/state behavior. Otherwise confirm the candidate has no GBA entry.
- Test DATA persistence, USB serial and MTP file transfer on the physical
  gadget. A QEMU UART, dummy ALSA or MTP packet harness cannot verify these.
- Record the image SHA on the card under test. The maintainer approves that
  exact SHA only after source, license and physical evidence are reviewed.
