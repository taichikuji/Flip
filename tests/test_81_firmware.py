"""Use synthetic program/ROM data, and the pinned boot snapshot only as local input."""
import ctypes as C
from pathlib import Path
import sys
import tarfile
import tempfile

core = C.CDLL(sys.argv[1])
ENV = C.CFUNCTYPE(C.c_bool, C.c_uint, C.c_void_p)
LOG = C.CFUNCTYPE(None, C.c_int, C.c_char_p)

class Variable(C.Structure):
    _fields_ = [('key', C.c_char_p), ('value', C.c_char_p)]

class Game(C.Structure):
    _fields_ = [('path', C.c_char_p), ('data', C.c_void_p), ('size', C.c_size_t), ('meta', C.c_char_p)]

with tarfile.open(sys.argv[2]) as source:
    snapshot = next(m for m in source if m.name.endswith('/src/snaps/zx81_16k.z81'))
    fixture = source.extractfile(snapshot).read()

with tempfile.TemporaryDirectory() as work:
    directory = work.encode()
    root = Path(work)
    @LOG
    def log(level, message):
        pass
    defaults = {}
    @ENV
    def env(command, data):
        if command == 9:
            C.cast(data, C.POINTER(C.c_char_p))[0] = directory
            return True
        if command == 16:
            variables = C.cast(data, C.POINTER(Variable))
            i = 0
            while variables[i].key:
                defaults[variables[i].key] = variables[i].value.split(b';', 1)[1].strip().split(b'|')[0]
                i += 1
            return True
        if command == 15:
            if "--no-options" in sys.argv[3:]:
                return False
            var = C.cast(data, C.POINTER(Variable)).contents
            var.value = defaults.get(var.key)
            return var.value is not None
        if command == 27:
            C.cast(data, C.POINTER(C.c_void_p))[0] = C.cast(log, C.c_void_p)
            return True
        return command == 10
    core.retro_set_environment.argtypes = [ENV]
    core.retro_set_environment(env)
    core.retro_load_game.argtypes = [C.POINTER(Game)]
    core.retro_load_game.restype = C.c_bool
    data = C.create_string_buffer(bytes(32))
    game = Game(b'fixture.p', C.cast(data, C.c_void_p), 32, None)
    core.retro_init()
    assert not core.retro_load_game(C.byref(game))
    (root / 'zx81.rom').write_bytes(bytes(8192))
    assert not core.retro_load_game(C.byref(game))
    (root / 'zx81_16k.z81').write_bytes(bytes(905))
    assert not core.retro_load_game(C.byref(game))
    (root / 'zx81_16k.z81').write_bytes(fixture)
    assert core.retro_load_game(C.byref(game))
    core.retro_reset()
    core.retro_unload_game()
    core.retro_deinit()
print('PASS: EightyOne rejects missing/wrong firmware and initializes/reset with pinned boot state')
