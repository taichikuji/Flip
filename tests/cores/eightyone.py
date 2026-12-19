"""Smoke-test an EightyOne-linked probe using only synthetic inputs."""
from pathlib import Path
import subprocess
import sys
import tempfile

command = sys.argv[1:]
if not command:
    raise SystemExit("usage: eightyone.py PROBE [or qemu-arm -L SYSROOT PROBE]")

with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    (root / "fixture.p").write_bytes(bytes(64))
    firmware = root / "zx81.rom"
    for size in (None, 8191, 8193, 8192):
        if size is not None:
            firmware.write_bytes(bytes(size))
        result = subprocess.run([*command, "fixture.p"], cwd=root,
                                capture_output=True, text=True, timeout=20)
        if size == 8192:
            assert result.returncode == 0 and "RESULT frames=" in result.stdout, result
        else:
            assert result.returncode == 3 and "8192-byte zx81.rom" in result.stderr, result

print("PASS: missing, truncated and oversized firmware rejected; synthetic firmware rendered frames")
