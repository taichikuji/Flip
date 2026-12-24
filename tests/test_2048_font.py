"""Smoke-test the real patched 2048 libretro core built for the host."""
import ctypes as C
import sys

core = C.CDLL(sys.argv[1])
ENV = C.CFUNCTYPE(C.c_bool, C.c_uint, C.c_void_p)
VIDEO = C.CFUNCTYPE(None, C.c_void_p, C.c_uint, C.c_uint, C.c_size_t)
POLL = C.CFUNCTYPE(None)
INPUT = C.CFUNCTYPE(C.c_int16, C.c_uint, C.c_uint, C.c_uint, C.c_uint)
frames = []

@ENV
def env(command, data):
    return command in (10, 11, 18)

@VIDEO
def video(data, width, height, pitch):
    if data:
        frames.append((width, height, C.string_at(data, height * pitch)))

@POLL
def poll():
    pass

@INPUT
def input_state(port, device, index, key):
    return 0

for fn, cb in [('retro_set_environment', env), ('retro_set_video_refresh', video),
               ('retro_set_input_poll', poll), ('retro_set_input_state', input_state)]:
    f = getattr(core, fn)
    f.argtypes = [type(cb)]
    f(cb)
core.retro_load_game.argtypes = [C.c_void_p]
core.retro_load_game.restype = C.c_bool
core.retro_init()
try:
    assert core.retro_load_game(None)
    for _ in range(5):
        core.retro_run()
    assert len(frames) == 5
    width, height, image = frames[-1]
    assert width > 0 and height > 0 and len(set(image)) > 8
    core.retro_unload_game()
finally:
    core.retro_deinit()
print(f'PASS: patched 2048 rendered {len(frames)} nonempty frames ({width}x{height})')
