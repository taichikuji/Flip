"""A private checkout must still produce a usable read-only system for Music."""
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from build import set_runtime_permissions

with tempfile.TemporaryDirectory() as work:
    root = Path(work) / "root"
    for name in ("bin", "usr/share/alsa/pcm", "usr/lib", "lib", "etc/retroarch-filters", "root"):
        (root / name).mkdir(parents=True, exist_ok=True)
    for path in [root, *root.rglob("*")]:
        path.chmod(0o700)
    for name in ("usr/share/alsa/alsa.conf", "usr/share/alsa/pcm/default.conf",
                 "usr/lib/libasound.so.2.0.0", "etc/passwd", "etc/retroarch-filters/gba-mix.filt"):
        (root / name).touch(mode=0o600)
    (root / "bin/flip-music").touch(mode=0o700)
    (root / "usr/lib/libasound.so.2").symlink_to("libasound.so.2.0.0")
    outside = Path(work) / "private"
    outside.touch(mode=0o600)
    (root / "usr/share/alsa/link").symlink_to(outside)

    set_runtime_permissions(root)
    for path in [root, *root.rglob("*")]:
        if path.is_symlink() or path == root / "root":
            continue
        expected = 0o755 if path.is_dir() or path.name == "flip-music" else 0o644
        assert path.stat().st_mode & 0o777 == expected, path
    assert (root / "root").stat().st_mode & 0o777 == 0o700
    assert outside.stat().st_mode & 0o777 == 0o600
    print("PASS: public runtime paths survive a private checkout without following links")
