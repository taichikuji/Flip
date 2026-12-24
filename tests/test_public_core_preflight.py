"""A catalog, a filename, or a code license cannot vouch for a different ELF."""
from contextlib import redirect_stdout
import hashlib
import io
from pathlib import Path
import runpy
import tempfile
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))

preflight = runpy.run_path("scripts/check-games-licenses.py")["public_core_preflight"]
core = b"\x7fELF test fixture"
pinned = {"gearboy": ["", "", "", hashlib.sha256(core).hexdigest()]}
report = "|`gearboy`|Fixture|"

with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    installed = root / "usr/lib/libretro"
    installed.mkdir(parents=True)
    metadata = root / "usr/share/libretro/systems"
    metadata.parent.mkdir(parents=True)
    metadata.write_text("gearboy\tGame Boy\tgb\n")
    elf = installed / "gearboy_libretro.so"
    elf.write_bytes(core)

    def rejected(expected, **kwargs):
        case = {"catalog": pinned, "report": report} | kwargs
        output = io.StringIO()
        try:
            with redirect_stdout(output):
                preflight(root, **case)
        except ValueError as exc:
            assert expected in output.getvalue() + str(exc), (output.getvalue(), exc)
        else:
            raise AssertionError(f"accepted case expecting {expected!r}")

    preflight(root, pinned, report)
    rejected("not in the pinned catalog", catalog={})
    elf.write_bytes(core + b" altered")
    rejected("binary differs")
    elf.unlink()
    rejected("do not match the installed catalog")
    alternate = root / "elsewhere"
    alternate.write_bytes(core)
    elf.symlink_to(alternate)
    rejected("not a regular core file")
    elf.unlink()
    elf.write_bytes(b"not an ELF")
    rejected("not an ELF core")

print("PASS: core inventory check rejects changed, missing and substituted cores")

# A source-built core must be matched against the exact artifact manifest;
# every other bundle core still matches its independent stock/override pin.
from build import selected_cores, source_built_cores
with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    installed = root / 'usr/lib/libretro'
    installed.mkdir(parents=True)
    metadata = root / 'usr/share/libretro/systems'
    metadata.parent.mkdir(parents=True)
    selected = {row[0] for row in selected_cores(True, bundle=True)}
    report = '\n'.join(f'|`{key}`|' for key in selected)
    catalog = {key: ['', '', '', hashlib.sha256(core).hexdigest()] for key in selected}
    metadata.write_text(''.join(f'{key}\tFixture\tgb\n' for key in sorted(selected)))
    manifest = root / 'build.binaries'
    rows = []
    for key in sorted(selected):
        data = core + key.encode() if key in source_built_cores() else core
        (installed / (key + '_libretro.so')).write_bytes(data)
        rows.append(f'{hashlib.sha256(data).hexdigest()}  SYSTEM/usr/lib/libretro/{key}_libretro.so\n')
    manifest.write_text(''.join(rows))
    preflight(root, catalog, report, manifest)
    (installed / '2048_libretro.so').write_bytes(core + b'wrong font')
    try:
        preflight(root, catalog, report, manifest)
    except ValueError:
        pass
    else:
        raise AssertionError('changed rebuilt core accepted')
print('PASS: bundle manifest verifies exact selection and source-built core digests')
