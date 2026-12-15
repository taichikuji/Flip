"""Check the actual FLIPROOT inode records, independent of the builder's uid."""
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from build import copy_bytes

with tempfile.TemporaryDirectory() as work:
    partition = Path(work) / "root.btrfs"
    with Path(sys.argv[1]).open("rb") as image, partition.open("wb") as out:
        # Start and length in sectors from the second MBR partition entry.
        start, length = struct.unpack_from("<II", image.read(512), 446 + 16 + 8)
        image.seek(start * 512)
        copy_bytes(image, out, length * 512)
    dump = subprocess.check_output(
        ["btrfs", "inspect-internal", "dump-tree", "-t", "5", partition], text=True
    )

# Read metadata directly. Restoring to a host directory can substitute its owner.
modes = {}
for inode, mode, uid, gid in re.findall(
    r"key \((\d+) INODE_ITEM 0\) itemoff .*\n.*\n.* mode (\d+) links \d+ uid (\d+) gid (\d+)", dump
):
    assert uid == gid == "0", f"FLIPROOT inode {inode} owned by {uid}:{gid}"
    modes[inode] = int(mode, 8)
assert modes and len(modes) == dump.count("INODE_ITEM 0) itemoff")
children = {(parent, name): inode for inode, parent, name in re.findall(
    r"key \((\d+) INODE_REF (\d+)\).*\n.* name: (.+)", dump
)}

for path, expected in (("/", 0o40755), ("/root", 0o40700), ("/bin/flip-music", 0o100755),
                       ("/usr/share/alsa/alsa.conf", 0o100644)):
    inode = "256"  # Btrfs root directory
    for name in Path(path).parts[1:]:
        assert modes[inode] & 0o001, f"UID 1001 cannot traverse parent of {name}"
        inode = children[inode, name]
    assert modes[inode] == expected, (path, oct(modes[inode]))
    print(f"PASS: {path} 0:0 {expected & 0o7777:04o}")
print(f"PASS: all {len(modes)} FLIPROOT inodes owned by 0:0")
