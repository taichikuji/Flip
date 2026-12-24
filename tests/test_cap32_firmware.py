"""Verify Cap32 firmware selection using local inputs, never distribute firmware."""
import ctypes as C
from pathlib import Path
from importlib import import_module
import sys
import tarfile
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
prepare = import_module('prepare-cap32')
core = C.CDLL(sys.argv[1])
ENV = C.CFUNCTYPE(C.c_bool, C.c_uint, C.c_void_p)
core.retro_load_game.argtypes = [C.c_void_p]
core.retro_load_game.restype = C.c_bool

class Variable(C.Structure):
    _fields_ = [('key', C.c_char_p), ('value', C.c_char_p)]

with tempfile.TemporaryDirectory() as work:
    directory = work.encode()
    root = Path(work) / 'cap32'
    root.mkdir()

    defaults = {}
    @ENV
    def env(command, data):
        if command in (9, 30, 31):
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
            var = C.cast(data, C.POINTER(Variable)).contents
            var.value = defaults.get(var.key)
            return var.value is not None
        return command == 10

    core.retro_set_environment.argtypes = [ENV]
    core.retro_set_environment(env)
    core.retro_init()
    assert not core.retro_load_game(None)
    core.retro_deinit()
    with tarfile.open(sys.argv[2]) as source:
        for member in source:
            if '/cap32/rom/' not in member.name or not member.name.endswith('.h'):
                continue
            code = source.extractfile(member).read().decode()
            for match in prepare.pattern.finditer(code):
                (root / (match.group(2) + '.bin')).write_bytes(prepare.payload(match.group(4)))
    assert len(list(root.iterdir())) == 8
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
print('PASS: Cap32 rejects missing and invalid firmware; initializes with exact local firmware')
