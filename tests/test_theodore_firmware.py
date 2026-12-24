"""Verify the exact ROM loader using the local pinned source, never ship ROMs."""
import ctypes as C
from pathlib import Path
import re
import sys
import tarfile
import tempfile

core = C.CDLL(sys.argv[1])
ENV = C.CFUNCTYPE(C.c_bool, C.c_uint, C.c_void_p)
core.retro_load_game.restype = C.c_bool
core.retro_load_game.argtypes = [C.c_void_p]

with tempfile.TemporaryDirectory() as work:
    directory = work.encode()
    root = Path(work) / 'theodore'
    root.mkdir()
    @ENV
    def env(command, data):
        if command == 9:
            C.cast(data, C.POINTER(C.c_char_p))[0] = directory
            return True
        return command == 10
    core.retro_set_environment.argtypes = [ENV]
    core.retro_set_environment(env)
    core.retro_init()
    assert not core.retro_load_game(None)
    core.retro_deinit()
    with tarfile.open(sys.argv[2]) as source:
        for member in source:
            if '/src/rom/' not in member.name or not member.name.endswith('.inc'):
                continue
            code = source.extractfile(member).read().decode()
            for name, array in re.findall(r'char (\w+_rom)\[\]\s*=\s*\{(.*?)\};', code, re.S):
                (root / (name + '.bin')).write_bytes(bytes(int(x, 16) for x in re.findall(r'0x[0-9a-fA-F]{2}\b', array)))
    assert len(list(root.iterdir())) == 18
    first = next(root.iterdir())
    original = first.read_bytes()
    first.write_bytes(bytes(len(original)))
    core.retro_init()
    assert not core.retro_load_game(None)
    core.retro_deinit()
    first.write_bytes(original)
    core.retro_init()
    assert core.retro_load_game(None)
    core.retro_unload_game()
    core.retro_deinit()
print('PASS: Theodore rejects missing and invalid ROMs; initializes with exact local firmware')
