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
assert all(row[-1] != "?" for row in gitlinks)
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

# Exercise the source index using the official v1.0.0 manifest.
spec = importlib.util.spec_from_file_location('index', scripts / 'index-bundle-sources.py')
index = importlib.util.module_from_spec(spec)
spec.loader.exec_module(index)
selected = {row[0]: row[6] for row in sources.selected_cores(True, bundle=True)}
manifest = scripts.parent / 'docs/release-audit/v1.0.0/Flip-v90-v1.0.0.img.binaries'
assert hashlib.sha256(manifest.read_bytes()).hexdigest() == 'e4f51a098b4c1e94f68ccf279cc5e284b6c1945fa5550b80ac60c6ba14f08cb2'
for line in manifest.read_text().splitlines():
    _, path = line.split('  ', 1)
    assert all(index.references(path, selected)), path
assert all(index.references('SYSTEM/usr/lib/flip-miyoo/config-save.so', selected))
try:
    index.references('SYSTEM/bin/unknown', selected)
except ValueError:
    pass
else:
    raise AssertionError('unmapped new binary accepted')
print('PASS: all expected boot/ELF source references indexed; unknown binary rejected')

with tempfile.TemporaryDirectory() as work:
    work = Path(work)
    index.main(manifest, work / 'index')
    lines = manifest.read_text().splitlines(True)
    for key in ('picodrive', 'snes9x2002', 'gearboy'):
        line = next(row for row in lines if row.endswith(f'/{key}_libretro.so\n'))
        bad = work / 'bad'
        bad.write_text(manifest.read_text().replace(line, '0' * 64 + line[64:]))
        try:
            index.main(bad, work / key)
        except ValueError as exc:
            assert key in str(exc)
        else:
            raise AssertionError(f'wrong recipe assigned to {key}')
