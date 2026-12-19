"""A catalog, a filename, or a code license cannot vouch for a different ELF."""
from contextlib import redirect_stdout
import hashlib
import io
from pathlib import Path
import runpy
import tempfile

preflight = runpy.run_path("scripts/check-games-licenses.py")["public_core_preflight"]
core = b"\x7fELF test fixture"
pinned = {"gearboy": ["", "", "", hashlib.sha256(core).hexdigest()]}
report = "|`gearboy`|Source|Fixture|"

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
    rejected("gearboy: Hold", report=report.replace("Source", "Hold"))
    rejected("gearboy: Restricted", report=report.replace("Source", "Restricted"))
    rejected("not in the reviewed catalog", catalog={})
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

print("PASS: public core preflight rejects held, changed, missing and substituted cores")
