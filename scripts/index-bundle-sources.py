#!/usr/bin/env python3
"""Index each emitted binary against the staged source input and recipe."""
from pathlib import Path
import sys

from build import KIT, REFERENCE_CORES, selected_cores, source_built_cores

GITLINKS = {line.split('\t', 1)[0] for line in (KIT / 'licenses/beta2-gitlinks.tsv').read_text().splitlines()}

RUNTIME = 'runtime-inputs/'
FLIP = RUNTIME + 'flip-source.tar.gz'
KERNEL = ';'.join((RUNTIME + 'miyoo-kernel.tar.gz', RUNTIME + 'kernel.config', FLIP))
BUILDROOT = RUNTIME + 'buildroot-output/legal-info/'
PACKAGES = {
    'libc.so': 'musl', 'libgcc_s.so.1': 'host-gcc-final', 'libstdc++.so.6': 'host-gcc-final',
    'libSDL-1.2.so.0': 'sdl', 'libSDL_gfx.so.13': 'sdl_gfx',
    'libSDL_image-1.2.so.0': 'sdl_image', 'libSDL_ttf-2.0.so.0': 'sdl_ttf',
    'libbz2.so.1.0': 'bzip2', 'libfreetype.so.6': 'freetype', 'libjpeg.so.9': 'libjpeg',
    'liblzma.so.5': 'xz', 'libmpg123.so.0': 'mpg123', 'libogg.so.0': 'libogg',
    'libpng16.so.16': 'libpng', 'libspeex.so.1': 'speex', 'libtiff.so.6': 'tiff',
    'libts.so.0': 'tslib', 'libvorbisidec.so.1': 'tremor', 'libwebp.so.7': 'webp',
    'libxml2.so.2': 'libxml2', 'libz.so.1': 'libzlib', 'libzip.so.5': 'libzip',
    'libasound.so.2.0.0': 'alsa-lib',
    'retroarch': 'retroarch', 'mkfs.fat': 'dosfstools', 'aplay': 'alsa-utils', 'umtprd': 'umtprd',
}


def references(path, cores, digest=None):
    filename = Path(path).name
    if path == 'pre-BOOT/gap.bin':
        return RUNTIME + 'uboot-source.tar.gz', 'U-Boot config miyoo_defconfig'
    if path in ('BOOT/zImage', 'BOOT/suniv-f1c100s-miyoo.dtb') or path.startswith('SYSTEM/lib/modules/'):
        return KERNEL, 'kernel/build.sh; source-pin DTB and Flip backlight modification'
    if path in ('BOOT/boot.scr', 'SYSTEM/usr/lib/flip-miyoo/boot-video.so',
                'SYSTEM/usr/lib/flip-miyoo/config-save.so') or path.startswith('SYSTEM/bin/flip-'):
        if filename == 'flip-music':
            return FLIP + ';' + RUNTIME + 'mpg123.tar.bz2', 'scripts/build-music.sh'
        return FLIP, 'build.sh; scripts/build.py'
    if path == 'SYSTEM/bin/st-sdl':
        return FLIP + ';' + RUNTIME + 'st.tar.gz', 'scripts/st-sdl.patch'
    if path == 'SYSTEM/bin/busybox':
        return RUNTIME + 'debian/busybox', 'Debian 1.37.0-6 source package'
    if path.startswith('SYSTEM/usr/lib/libretro/') and filename.endswith('_libretro.so'):
        key = filename.removesuffix('_libretro.so')
        if key not in cores:
            raise ValueError(f'core outside bundle selection: {key}')
        location = 'core-inputs/cores/' + key
        if key in GITLINKS:
            location += ';core-inputs/gitlinks/' + key
        location += ';core-inputs/notices/' + key
        if key in ('picodrive', 'snes9x2002') and digest == REFERENCE_CORES[key][0]:
            return location, 'historical v1.0.0 variant: exact recipe unavailable'
        if key in source_built_cores():
            if (KIT / f'scripts/patches/{key}-repair.patch').is_file():
                return location, f'scripts/prepare-core-repair.sh; scripts/build-core-repair.sh ({key})'
            return location, f'scripts/prepare-{key}.sh; scripts/build-{key}.sh'
        if key == 'gpsp':
            return location, 'scripts/build-games-from-source.sh (4 MiB variant)'
        return location, 'runtime-inputs/buildroot/package/libretro-' + cores[key]
    if filename in PACKAGES:
        package = PACKAGES[filename]
        return BUILDROOT, 'Buildroot package ' + package
    raise ValueError(f'no source reference defined for {path}')


def main(manifest, output):
    selected = selected_cores(True, bundle=True)
    cores = {row[0]: row[6] for row in selected}
    rebuilt = set(source_built_cores())
    remaining = {f'SYSTEM/usr/lib/libretro/{key}_libretro.so':
                 None if key in rebuilt else REFERENCE_CORES.get(key, (digest,))[0]
                 for key, _, _, digest, *_ in selected}
    rows = [line.split('  ', 1) for line in manifest.read_text().splitlines()]
    for digest, path in rows:
        if path.startswith('SYSTEM/usr/lib/libretro/'):
            if path not in remaining or remaining.pop(path) not in (None, digest):
                raise ValueError(f'unexpected or mismatched core: {path}')
    if remaining:
        raise ValueError(f'missing core: {next(iter(remaining))}')
    with output.open('x') as table:
        print('binary\tsha256\tsource_inputs\trecipe', file=table)
        for digest, path in rows:
            sources, recipe = references(path, cores, digest)
            print(path, digest, sources, recipe, sep='\t', file=table)


if __name__ == '__main__':
    main(Path(sys.argv[1]), Path(sys.argv[2]))
