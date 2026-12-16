"""Extract the lab core directory from Flip's verified Beta 2 musl input."""
from pathlib import Path
import subprocess
import sys
import tempfile
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
from build import IMG, RELEASE_SHA, check_hash, copy_bytes

archive, output = map(Path, sys.argv[1:])
check_hash(archive, RELEASE_SHA)
output.mkdir()
with tempfile.TemporaryDirectory() as work:
    main = Path(work) / "main.btrfs"
    with ZipFile(archive) as z, z.open(IMG) as image, main.open("wb") as file:
        image.seek(1323008 * 512)
        copy_bytes(image, file, 1577472 * 512)
    subprocess.run(["btrfs", "restore", "--path-regex",
                    r"^/(|[.]retroarch(|/cores(|/.*[.]so)))$", main, output], check=True)
