#!/usr/bin/env python3
"""Collect exact, checksum-pinned core source inputs and notices for a bundle.

This directory is private build input, not a redistributable source archive.
Buildroot patches/configuration, nested sources and the selected rebuilt variants
must accompany the final corresponding source submission.
"""
from concurrent.futures import ThreadPoolExecutor
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import os

from build import KIT, SCRIPTS, selected_cores, source_built_cores


# Additional, concrete embedded-data or dependency notices at the exact
# pinned revisions. Preserve their original relative paths.
EXTRA_NOTICES = {
    'bluemsx': ('Src/VideoChips/V9938.h',),
    'fuse': ('fuse/roms/README.copyright', 'fuse/COPYING', 'libspectrum/COPYING',
             'libspectrum/buffer_license.txt', 'bzip2/LICENSE', 'zlib/README'),
    'jumpnbump': ('README.md',),
    'picodrive': ('cpu/cz80/readme.txt', 'zlib/README'),
    'quasi88': ('src/snddrv/license.txt', 'src/fmgen/readme.txt'),
    'mrboom': ('libretro/ibxm/README',),
}

def fetch(url, digest, dest):
    cached = Path(os.environ.get('FLIP_GAMES_CACHE', '/nonexistent')) / dest.name
    if cached.is_file():
        shutil.copyfile(cached, dest)
    else:
        subprocess.run(['curl', '-fsSL', '--retry', '2', '--connect-timeout', '20',
                        '--max-time', '900', '-o', str(dest), '--', url], check=True)
    with dest.open('rb') as f:
        if hashlib.file_digest(f, 'sha256').hexdigest() != digest:
            raise ValueError(f'{dest.name}: source archive checksum mismatch')


def copy_notice(archive, relative, dest):
    with tarfile.open(archive, 'r:*') as tar:
        members = [m for m in tar if m.name.partition('/')[2] == relative]
        if len(members) != 1 or not members[0].isfile() or not 0 < members[0].size <= 2**22:
            raise ValueError(f'{archive.name}: missing or ambiguous notice {relative}')
        dest.write_bytes(tar.extractfile(members[0]).read())


def stage_core(row, dest):
    name, digest, url, evidence = row
    core = dest / 'cores' / name
    core.mkdir()
    notices = dest / 'notices' / name
    notices.mkdir()
    with tempfile.TemporaryDirectory(dir=dest) as scratch:
        archive = Path(scratch) / f'{name}.tar.gz'
        fetch(url, digest, archive)
        copy_notice(archive, evidence, notices / Path(evidence).name)
        for path in EXTRA_NOTICES.get(name, ()):
            notice = notices / path
            notice.parent.mkdir(parents=True, exist_ok=True)
            copy_notice(archive, path, notice)
        if name in source_built_cores():
            # Use precisely the same firmware/font-free source as the build.
            for row in (SCRIPTS / 'source-built-extras.tsv').read_text().splitlines():
                key, filename, digest, url = row.split('\t')
                if key == name:
                    fetch(url, digest, Path(scratch) / filename)
            if (SCRIPTS / f'patches/{name}-repair.patch').is_file():
                subprocess.run(['bash', str(SCRIPTS / 'prepare-core-repair.sh'), name,
                                str(archive), str(core / 'source')], check=True)
            else:
                subprocess.run(['bash', str(SCRIPTS / f'prepare-{name}.sh'), str(archive),
                                str(core / 'source')], check=True)
            if name == 'snes9x2002':
                shutil.copyfile(core / 'source/romdev-IPL-MIT.txt', notices / 'romdev-IPL-MIT.txt')
            if name == '2048':
                shutil.copyfile(KIT / 'licenses/TIC-80.txt', notices / 'TIC-80.txt')
        else:
            shutil.move(archive, core / archive.name)


def stage_gitlink(row, dest):
    key, path, url, commit, evidence = row
    # Put gitlinks at their declared paths beneath a separate tree; never
    # follow URL or commit from the working tree of an upstream repository.
    output = dest / 'gitlinks' / key / path
    output.mkdir(parents=True)
    with tempfile.TemporaryDirectory(dir=dest) as scratch:
        subprocess.run(['git', 'init', '-q', scratch], check=True)
        subprocess.run(['git', '-C', scratch, 'fetch', '-q', '--depth=1', url, commit], check=True)
        actual = subprocess.check_output(['git', '-C', scratch, 'rev-parse', 'FETCH_HEAD'], text=True).strip()
        if actual != commit:
            raise ValueError(f'{key}/{path}: gitlink revision mismatch')
        with (output / 'source.tar.gz').open('xb') as tar:
            subprocess.run(['git', '-C', scratch, 'archive', '--format=tar.gz', actual], stdout=tar, check=True)
        notice_dir = dest / 'notices' / key / 'gitlinks' / path
        notice_dir.mkdir(parents=True, exist_ok=True)
        extra = {'cpu/cyclone': 'License-GPLv2.txt', 'frontend/libpicofe': 'arm/neon_scale_license.txt',
                 'platform/libpicofe': 'arm/neon_scale_license.txt'}.get(path)
        for name in (evidence, extra) if extra else (evidence,):
            notice = subprocess.check_output(['git', '-C', scratch, 'show', actual + ':' + name])
            if not notice:
                raise ValueError(f'{key}/{path}: empty notice')
            if name == evidence:
                (output / 'NOTICE').write_bytes(notice)
            (notice_dir / ('NOTICE' if name == evidence else Path(name).name)).write_bytes(notice)
        (output / 'revision.txt').write_text(f'{url}\n{commit}\n{evidence}\n')


def source_rows():
    selected = {row[0] for row in selected_cores(True, bundle=True)}
    pins = [line.split('\t') for line in (KIT / 'licenses/beta2-sources.tsv').read_text().splitlines()]
    result = [row for row in pins if row[0] in selected]
    if len(result) != len(selected) or {row[0] for row in result} != selected:
        raise ValueError('bundle source pins do not match selected cores')
    gitlinks = [line.split('\t') for line in (KIT / 'licenses/beta2-gitlinks.tsv').read_text().splitlines()]
    # ECWolf's src/libretro/Makefile.common uses libretro-common, not the
    # standalone port's SDL submodules. Keep all upstream pins in licenses/.
    standalone = {'deps/SDL', 'deps/SDL_mixer', 'deps/SDL_net'}
    return result, [row for row in gitlinks if row[0] in selected
                    and not (row[0] == 'ecwolf' and row[1] in standalone)]


def main(dest):
    pins, gitlinks = source_rows()
    dest.mkdir()
    for subdir in ('cores', 'notices', 'gitlinks'):
        (dest / subdir).mkdir()
    for name in ('beta2-sources.tsv', 'beta2-gitlinks.tsv'):
        rows = pins if name == 'beta2-sources.tsv' else gitlinks
        (dest / name).write_text(''.join('\t'.join(row) + '\n' for row in rows))
    with ThreadPoolExecutor(max_workers=4) as pool:
        for _ in pool.map(lambda row: stage_core(row, dest), pins):
            pass
        for _ in pool.map(lambda row: stage_gitlink(row, dest), gitlinks):
            pass
    # Emit this marker only after all pinned inputs have arrived and matched.
    with (dest / 'CORE-INPUTS-SHA256SUMS').open('x') as sums:
        for path in sorted(dest.rglob('*')):
            if path.is_file() and path != dest / 'CORE-INPUTS-SHA256SUMS':
                with path.open('rb') as f:
                    digest = hashlib.file_digest(f, 'sha256').hexdigest()
                print(f'{digest}  {path.relative_to(dest)}', file=sums)


if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit('Usage: stage-bundle-sources.py NEW-PRIVATE-OUTPUT-DIRECTORY')
    main(Path(sys.argv[1]).resolve())
