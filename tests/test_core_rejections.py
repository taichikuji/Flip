"""Reproduce the repaired startup/exit paths on ARM926 using synthetic inputs."""
from pathlib import Path
import struct
import subprocess as sp
import sys
import tempfile
from zipfile import ZipFile, ZIP_DEFLATED

root, headers = (Path(arg).resolve() for arg in sys.argv[1:3])
probe = Path(__file__).with_name('cores') / 'probe.c'
with tempfile.TemporaryDirectory() as work:
    work = Path(work)
    lib = work / 'libcandidate.so'
    lib.symlink_to(root / 'usr/lib/libretro/gearboy_libretro.so')
    sp.run(['zig', 'cc', '-target', 'arm-linux-musleabi', '-mcpu=arm926ej_s',
            '-Os', '-dynamic', '-I', headers, probe, '-L', work,
            '-lcandidate', '-o', work / 'probe'], check=True)

    def test(core, arg, status, marker):
        lib.unlink()
        lib.symlink_to(root / 'usr/lib/libretro' / (core + '_libretro.so'))
        with tempfile.TemporaryDirectory(dir=work) as folder:
            result = sp.run(['qemu-arm', '-cpu', 'arm926', '-L', root,
                             '-E', f'LD_PRELOAD={root}/lib/libgcc_s.so.1',
                             '-E', f'LD_LIBRARY_PATH={work}:{root}/usr/lib/flip-miyoo',
                             work / 'probe', arg], cwd=folder,
                            capture_output=True, timeout=35)
        output = result.stdout.decode(errors='replace') + result.stderr.decode(errors='replace')
        assert result.returncode == status and marker in output, (core, result.returncode, output)
        print(f'PASS: {core}: {Path(arg).name} -> {marker}')

    sys.path.insert(0, str(probe.parent))
    from fixtures import put
    plain = put(32768, (0, '78 a9 0f 8d 00 21 9c 21 21 e8 8e 22 21 8e 22 21 80 f4'),
                (0x7fc0, b'FLIP'.ljust(21) + bytes.fromhex('20 00 05 00 01 00 00 ff ff 00 00')),
                (0x7ffc, '00 80'))
    (work / 'plain.sfc').write_bytes(plain)
    chip = bytearray(plain)
    chip[0x7fd6] = 3  # DSP cartridge, deliberately unsupported
    (work / 'dsp.sfc').write_bytes(chip)
    test('snes9x2002', work / 'plain.sfc', 0, 'RESULT frames=120')
    test('snes9x2002', work / 'dsp.sfc', 3, 'REJECT')

    fixtures = {
        'test.chf': b'\x55\x2b\x90\xfe' + bytes(2044),
        'test.int': bytes(16384),
        'test.dat': bytes(1024),
        'pak0.pak': b'PACK' + bytes(8),
        'bad.wad': b'IWAD' + struct.pack('<II', 0, 12),
    }
    for name, data in fixtures.items():
        (work / name).write_bytes(data)

    test('freechaf', work / 'test.chf', 0, 'RESULT frames=120')
    test('freeintv', work / 'test.int', 3, 'REJECT')
    test('jumpnbump', work / 'test.dat', 3, 'REJECT')
    test('numero', '--builtin', 0, 'RESULT frames=120')
    test('tyrquake', work / 'pak0.pak', 3, 'REJECT')
    test('prboom', work / 'bad.wad', 3, 'REJECT')
    for core in ('numero', 'tyrquake', 'prboom'):
        test(core, '--identify', 0, 'READY')

    # MAME 0.37b5 expects different CPU filenames from newer MAME.
    archive = work / 'pacman.zip'
    def make_board(prefix):
        with ZipFile(archive, 'w', ZIP_DEFLATED) as z:
            for ext in ('6e', '6f', '6h', '6j'):
                z.writestr(prefix + '.' + ext, b'\xc3\0\0'.ljust(4096, b'\0'))
            for ext in ('5e', '5f'):
                z.writestr('pacman.' + ext, bytes(4096))
            z.writestr('82s123.7f', bytes(32))
            for ext in ('4a', '1m', '3m'):
                z.writestr('82s126.' + ext, bytes(256))
    make_board('pacman')
    test('mame2000', archive, 3, 'REJECT')
    make_board('namcopac')
    test('mame2000', archive, 0, 'RESULT frames=120')
