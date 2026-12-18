#!/usr/bin/env python3
"""Build the synthetic 16 MiB motion fixture; keep generated ROMs outside Git."""
import argparse
from pathlib import Path
import struct
import subprocess as sp
import tempfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--cross', default='arm-linux-gnueabi-', help='ARM GNU compiler/binutils prefix')
p.add_argument('output', type=Path)
a = p.parse_args()
if a.output.exists() or a.output.is_symlink() or not a.output.parent.is_dir():
    p.error('output must be a new file in an existing directory')
with tempfile.TemporaryDirectory(dir=a.output.parent) as temp:
    elf, raw = (Path(temp) / name for name in ('motion.elf', 'motion.bin'))
    sp.run([a.cross+'gcc', '-march=armv4t', '-marm', '-nostdlib',
            '-Wl,--build-id=none,-Ttext=0x08000000', Path(__file__).with_suffix('.S'), '-o', elf], check=True)
    sp.run([a.cross+'objcopy', '-O', 'binary', elf, raw], check=True)
    with a.output.open('xb') as rom:
        rom.write(raw.read_bytes())
        rom.seek(16*1024**2-4)
        rom.write(struct.pack('<I', 0x001f))
print(a.output)
