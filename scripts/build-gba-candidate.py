#!/usr/bin/env python3
"""Assemble a new three-core test image from the reviewed standard image. Never update a card."""
import argparse
import hashlib
from pathlib import Path
import shutil
import struct
import subprocess as sp
import tempfile

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('base',type=Path)
p.add_argument('core',type=Path)
p.add_argument('info',type=Path)
p.add_argument('license',type=Path)
p.add_argument('output',type=Path)
a=p.parse_args()
if a.output.exists() or a.output.is_symlink() or not a.output.parent.is_dir():p.error('new output file required')
def sha(file):
    with file.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
for file,digest in ((a.base,'ad10f1ea05870af53f4385969ab9e1bd8a0fd3a3954db0473c0a28ca3d17c158'),(a.core,'b0235cc22d23420d7cdd496f2bda5a3d4a18bc0bca5aec0d12a04a25c0069f7d'),(a.info,'ec099aafce4e72b9fb41a92ff2d72c4fac2e107c0dd8521b1541c72e60b36307'),(a.license,'8177f97513213526df2cf6184d8ff986c675afb514d4e68a404010521b880643')):
    if sha(file)!=digest:p.error('input hash differs: '+str(file))
with tempfile.TemporaryDirectory(dir=a.output.parent) as temp:
    w=Path(temp);system=w/'system.squashfs';root=w/'root';new=w/'new.squashfs'
    with a.base.open('rb') as f:
        mbr=f.read(512);start,length=struct.unpack_from('<II',mbr,470)
        if mbr[440:444]!=b'FLPA' or (start,length)!=(18432,128*2048) or mbr[494:510]!=bytes(16):p.error('expected fresh standard image')
        f.seek(start*512)
        with system.open('wb') as out:
            for _ in range(length//2048):out.write(f.read(1024**2))
    sp.run(['unsquashfs','-no-progress','-d',root,system],check=True,umask=0o022)
    cores=root/'usr/lib/libretro'
    if {x.name for x in cores.iterdir()}!={'gambatte_libretro.so','gearboy_libretro.so'}:p.error('not the standard core set')
    shutil.copyfile(a.core,cores/'gpsp_libretro.so');(cores/'gpsp_libretro.so').chmod(0o644)
    meta=root/'usr/share/libretro'
    shutil.copyfile(a.info,meta/'gpsp_libretro.info');(meta/'gpsp_libretro.info').chmod(0o644)
    with (meta/'systems').open('a') as f:f.write('gpsp\tGBA - gpSP\tgba|bin|agb|gbz|u1\n')
    notice=root/'usr/share/licenses/retroarch'
    shutil.copyfile(a.license,notice/'gpSP-COPYING.txt');(notice/'gpSP-COPYING.txt').chmod(0o644)
    (notice/'GBA-CANDIDATE.txt').write_text('Experimental gpSP 4 MiB. Not qualified for GBA support.\nSource 092c5144827ee3ac07a6af9276244221c303ca41; same Miyoo patches and Bootlin SDK as build-games-from-source.sh.\nGPLv2; corresponding source is in Games-gpsp-inputs.tar.gz. See BUILD-INFO.txt and SHA256SUMS beside this test image.\nNo user ROM or proprietary BIOS is included. Physical Emerald motion/audio/saves/return required.\n')
    (notice/'GBA-CANDIDATE.txt').chmod(0o644)
    sp.run(['mksquashfs',root,new,'-comp','lz4','-b','65536','-all-root','-noappend','-no-progress','-processors','2','-all-time','1703980800','-mkfs-time','1703980800'],check=True)
    if new.stat().st_size>length*512:p.error('SYSTEM too large')
    def sparse_copy(src,dest,limit):
        while limit:
            data=src.read(min(limit,1024**2))
            if not data:raise EOFError('truncated input')
            if data.count(0)==len(data):dest.seek(len(data),1)
            else:dest.write(data)
            limit-=len(data)
    with a.base.open('rb') as base,a.output.open('xb') as out,new.open('rb') as built:
        sparse_copy(base,out,start*512)
        sparse_copy(built,out,new.stat().st_size)
        end=(start+length)*512
        out.seek(end);base.seek(end)
        sparse_copy(base,out,a.base.stat().st_size-end)
        out.truncate(a.base.stat().st_size)
print(sha(a.output),a.output)
