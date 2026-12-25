#!/usr/bin/env python3
"""Create a 70-core personal image from a new bundle and the user's legacy image.

No network access or changes to the input images. Never publish the output.
"""
import argparse
import lzma
from pathlib import Path
import shutil
import struct
import subprocess as sp
import tempfile

from build import SCRIPTS, check_hash, copy_bytes, selected_cores, write_manifest

LOCAL = {'reminiscence', 'xrick'}


def split_image(path, boot, system):
    opener = lzma.open if path.suffix == '.xz' else open
    with opener(path, 'rb') as src:
        mbr = src.read(512)
        if mbr[440:444] != b'FLPC' or mbr[510:] != b'\x55\xaa' or mbr[494:510] != bytes(16):
            raise ValueError('expected an unused compact Flip image (not an SD-card backup)')
        if struct.unpack_from('<II', mbr, 454) != (2048, 16384):
            raise ValueError('unexpected BOOT partition')
        start, sectors = struct.unpack_from('<II', mbr, 470)
        if start != 18432 or sectors not in (128 * 2048, 320 * 2048):
            raise ValueError('unexpected SYSTEM partition')
        gap = src.read(2048 * 512 - 512)
        with boot.open('xb') as dst:
            copy_bytes(src, dst, 16384 * 512)
        with system.open('xb') as dst:
            copy_bytes(src, dst, sectors * 512)
        if src.read(1):
            raise ValueError('unexpected data after SYSTEM')
    return mbr, gap, sectors * 512


def main(base, legacy, output):
    manifest = output.with_suffix('.img.binaries')
    if output.suffix != '.img' or output.exists() or output.is_symlink() or manifest.exists() or manifest.is_symlink():
        raise ValueError('output must be a new .img filename')
    if base.resolve() == legacy.resolve():
        raise ValueError('base and legacy must be different source images')
    selected = {row[0] for row in selected_cores(True, bundle=True)}
    rows = {row[0]: row for row in selected_cores(True)}
    if set(rows) - selected != LOCAL:
        raise ValueError('local core list is out of sync with bundle selection')
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        work = Path(tmp)
        boot, system = work / 'boot', work / 'system'
        mbr, gap, size = split_image(base, boot, system)
        old = work / 'legacy-system'
        split_image(legacy, work / 'legacy-boot', old)
        root, old_files = work / 'root', work / 'legacy'
        sp.run(['unsquashfs', '-no-progress', '-d', root, system], check=True)
        paths = [f'usr/{folder}/{key}_libretro.{ext}' for key in sorted(LOCAL)
                 for folder, ext in (('lib/libretro', 'so'), ('share/libretro', 'info'))]
        sp.run(['unsquashfs', '-no-progress', '-d', old_files, old, *paths], check=True)
        cores = root / 'usr/lib/libretro'
        meta = root / 'usr/share/libretro'
        if {p.name.removesuffix('_libretro.so') for p in cores.glob('*_libretro.so')} != selected:
            raise ValueError('base bundle core inventory does not match this checkout')
        if {p.name.removesuffix('_libretro.info') for p in meta.glob('*_libretro.info')} != selected:
            raise ValueError('base metadata does not match this checkout')
        catalog = {line.split('\t', 1)[0]: line for line in (meta / 'systems').read_text().splitlines()}
        if set(catalog) != selected:
            raise ValueError('base system catalog does not match this checkout')
        for key in sorted(LOCAL):
            row = rows[key]
            for path, digest in ((f'usr/lib/libretro/{key}_libretro.so', row[3]),
                                 (f'usr/share/libretro/{key}_libretro.info', row[5])):
                src = old_files / path
                if not src.is_file() or src.is_symlink():
                    raise ValueError(f'not a regular legacy file: {path}')
                check_hash(src, digest)
                shutil.copyfile(src, root / path)
                (root / path).chmod(0o644)
            catalog[key] = '\t'.join(row[:3])
        (meta / 'systems').write_text(''.join(catalog[key] + '\n' for key in rows))
        (meta / 'core_info.cache').unlink(missing_ok=True)
        notices = root / 'usr/share/licenses/retroarch'
        # Preserve source references for the two components copied from the user's image.
        (notices / 'beta2-sources.tsv').write_text((SCRIPTS.parent / 'licenses/beta2-sources.tsv').read_text())
        (notices / 'LOCAL-CORES.txt').write_text('Personal image; XRick and REminiscence copied from the supplied legacy image. Do not redistribute.\n')
        packed = work / 'packed'
        sp.run(['mksquashfs', root, packed, '-comp', 'lz4', '-b', '65536',
                '-all-root', '-noappend', '-no-progress', '-processors', '4'], check=True)
        if packed.stat().st_size > size:
            raise ValueError('SYSTEM partition is too small')
        with packed.open('r+b') as dst:
            dst.truncate(size)
        temp_image = work / 'result.img'
        with temp_image.open('xb') as dst:
            dst.write(mbr)
            dst.write(gap)
            for path in (boot, packed):
                with path.open('rb') as src:
                    shutil.copyfileobj(src, dst)
        write_manifest(work / 'manifest', root, boot, gap, len(rows))
        with output.open('xb') as dst, temp_image.open('rb') as src:
            shutil.copyfileobj(src, dst)
        with manifest.open('xb') as dst, (work / 'manifest').open('rb') as src:
            shutil.copyfileobj(src, dst)
    print(f'{output}: {len(rows)} cores; local-only image')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('base', type=Path)
    parser.add_argument('legacy', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    main(args.base, args.legacy, args.output)
