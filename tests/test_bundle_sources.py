"""Core source staging follows the bundle selection and validates actual bytes."""
import hashlib
import importlib.util
import io
from pathlib import Path
import sys
import tarfile
import tempfile
from unittest.mock import patch

scripts = Path(__file__).resolve().parents[1] / 'scripts'
sys.path.insert(0, str(scripts))
spec = importlib.util.spec_from_file_location('sources', scripts / 'stage-bundle-sources.py')
sources = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sources)
pins, gitlinks = sources.source_rows()
assert len(pins) == 68
assert {p[0] for p in pins} == {p[0] for p in sources.selected_cores(True, bundle=True)}
assert {r[0] for r in gitlinks} <= {p[0] for p in pins}
assert [r[1] for r in gitlinks if r[0] == 'ecwolf'] == ['src/libretro/libretro-common']
with tempfile.TemporaryDirectory() as work:
    work = Path(work)
    fixture = work / 'test.tar.gz'
    data = b'upstream fixture notice\n'
    with tarfile.open(fixture, 'w:gz') as tar:
        entry = tarfile.TarInfo('test-src/LICENSE')
        entry.size = len(data)
        tar.addfile(entry, io.BytesIO(data))
    with patch.dict('os.environ', {'FLIP_GAMES_CACHE': str(work)}):
        src = work / 'staging'
        src.mkdir()
        dest = src / 'test.tar.gz'
        digest = hashlib.sha256(fixture.read_bytes()).hexdigest()
        sources.fetch('https://invalid.example/test.tar.gz', digest, dest)
        sources.copy_notice(dest, 'LICENSE', src / 'NOTICE')
        assert (src / 'NOTICE').read_bytes() == data
        for digest in ('0' * 64,):
            try:
                sources.fetch('https://invalid.example/test.tar.gz', digest, dest)
            except ValueError:
                pass
            else:
                raise AssertionError('bad source checksum accepted')
        try:
            sources.copy_notice(dest, 'MISSING', src / 'NOTICE')
        except ValueError:
            pass
        else:
            raise AssertionError('missing license accepted')
print('PASS: bundle source pins match, checked archive and notice, rejected bad input')

# Exercise the source index using the previously recorded real image layout.
spec = importlib.util.spec_from_file_location('index', scripts / 'index-bundle-sources.py')
index = importlib.util.module_from_spec(spec)
spec.loader.exec_module(index)
selected = {row[0]: row[6] for row in sources.selected_cores(True, bundle=True)}
manifest = scripts.parent / 'docs/release-audit/dev31/Flip-v90-dev31-full.img.binaries'
entries = []
for line in manifest.read_text().splitlines():
    _, path = line.split('  ', 1)
    if path.startswith('SYSTEM/usr/lib/libretro/') and Path(path).name.removesuffix('_libretro.so') not in selected:
        continue
    assert all(index.references(path, selected)), path
    entries.append(path)
assert len(entries) == 127
try:
    index.references('SYSTEM/bin/unknown', selected)
except ValueError:
    pass
else:
    raise AssertionError('unmapped new binary accepted')
print('PASS: all expected boot/ELF source references indexed; unknown binary rejected')
