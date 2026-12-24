"""Synthetic CPU loop: no Vectrex firmware or commercial game is included."""
import ctypes as C
from pathlib import Path
import sys
import tempfile

core = C.CDLL(sys.argv[1])
ENV = C.CFUNCTYPE(C.c_bool, C.c_uint, C.c_void_p)
VIDEO = C.CFUNCTYPE(None, C.c_void_p, C.c_uint, C.c_uint, C.c_size_t)
POLL = C.CFUNCTYPE(None)
INPUT = C.CFUNCTYPE(C.c_int16, C.c_uint, C.c_uint, C.c_uint, C.c_uint)
AUDIO = C.CFUNCTYPE(None, C.c_int16, C.c_int16)

class Game(C.Structure):
    _fields_ = [('path', C.c_char_p), ('data', C.c_void_p), ('size', C.c_size_t), ('meta', C.c_char_p)]

with tempfile.TemporaryDirectory() as work:
    directory = work.encode()
    firmware = Path(work) / 'vectrex.bin'
    frames = []

    @ENV
    def env(command, data):
        if command == 9:  # RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY
            C.cast(data, C.POINTER(C.c_char_p))[0] = directory
            return True
        return command in (8, 10, 11)

    @VIDEO
    def video(data, width, height, pitch):
        if data:
            frames.append((width, height))

    @POLL
    def poll():
        pass

    @INPUT
    def input_state(*args):
        return 0

    @AUDIO
    def audio(left, right):
        pass

    for name, cb in [('retro_set_environment', env), ('retro_set_video_refresh', video),
                     ('retro_set_input_poll', poll), ('retro_set_input_state', input_state),
                     ('retro_set_audio_sample', audio)]:
        getattr(core, name).argtypes = [type(cb)]
        getattr(core, name)(cb)
    core.retro_load_game.argtypes = [C.POINTER(Game)]
    core.retro_load_game.restype = C.c_bool
    data = C.create_string_buffer(32)
    game = Game(b'fixture.vec', C.cast(data, C.c_void_p), len(data), None)
    core.retro_init()
    assert not core.retro_load_game(C.byref(game))
    firmware.write_bytes(bytes(8191))
    assert not core.retro_load_game(C.byref(game))
    firmware.write_bytes(bytes(8193))
    assert not core.retro_load_game(C.byref(game))
    # 6809 BRA -2 at E000, reset vector E000; a newly authored loop only.
    bios = bytearray(8192)
    bios[:2] = b'\x20\xfe'
    bios[-2:] = b'\xe0\x00'
    firmware.write_bytes(bios)
    assert core.retro_load_game(C.byref(game))
    core.retro_run()
    assert frames
    core.retro_unload_game()
    core.retro_deinit()
print('PASS: vecx rejected missing/short/oversized BIOS; synthetic firmware ran a frame')
