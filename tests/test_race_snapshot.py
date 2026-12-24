"""Use a synthetic NGP header and snapshot, not any original BIOS or game."""
import ctypes as C
from pathlib import Path
import sys
import tempfile

core = C.CDLL(sys.argv[1])
ENV = C.CFUNCTYPE(C.c_bool, C.c_uint, C.c_void_p)

class Game(C.Structure):
    _fields_ = [('path', C.c_char_p), ('data', C.c_void_p), ('size', C.c_size_t), ('meta', C.c_char_p)]

with tempfile.TemporaryDirectory() as work:
    directory = work.encode()
    snapshot = Path(work) / 'koyote.bin'
    rom = Path(work) / 'fixture.ngp'
    data = bytearray(65536)
    data[9:28] = b' BY SNK CORPORATION'
    data[0x23] = 0x10
    rom.write_bytes(data)
    game = Game(str(rom).encode(), None, 0, None)

    @ENV
    def env(command, data):
        if command in (9, 31):
            C.cast(data, C.POINTER(C.c_char_p))[0] = directory
            return True
        return command in (10, 11)

    core.retro_set_environment.argtypes = [ENV]
    core.retro_set_environment(env)
    core.retro_load_game.argtypes = [C.POINTER(Game)]
    core.retro_load_game.restype = C.c_bool
    core.retro_init()
    assert not core.retro_load_game(C.byref(game))
    snapshot.write_bytes(bytes(12287))
    assert not core.retro_load_game(C.byref(game))
    snapshot.write_bytes(bytes(12289))
    assert not core.retro_load_game(C.byref(game))
    snapshot.write_bytes(bytes(12288))
    assert core.retro_load_game(C.byref(game))
    core.retro_reset()
    core.retro_unload_game()
    core.retro_deinit()
print('PASS: RACE rejected missing, short and oversized snapshots; initialized/reset from synthetic state')
