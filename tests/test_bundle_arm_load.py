"""Load every source-built bundle core under the real ARM926 target libc."""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(sys.argv[1]).resolve()
kit = Path(__file__).resolve().parents[1]
cores = (kit / 'scripts/source-built-cores.txt').read_text().split()
with tempfile.TemporaryDirectory() as work:
    source = Path(work) / 'load.c'
    exe = Path(work) / 'load'
    source.write_text(r'''
#include <dlfcn.h>
#include <stdio.h>
int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    void *handle = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!handle) { fprintf(stderr, "%s\n", dlerror()); return 1; }
    unsigned (*version)(void) = dlsym(handle, "retro_api_version");
    return !version || version() != 1;
}
''')
    subprocess.run(['zig', 'cc', '-target', 'arm-linux-musleabi',
                    '-mcpu=arm926ej_s', '-Os', '-dynamic',
                    source, '-o', exe], check=True)
    for name in cores:
        core = root / 'usr/lib/libretro' / f'{name}_libretro.so'
        subprocess.run(['qemu-arm', '-cpu', 'arm926', '-L', root,
                        '-E', f'LD_LIBRARY_PATH={root}/usr/lib/flip-miyoo:{root}/usr/lib:{root}/lib',
                        '-E', f'LD_PRELOAD={root}/lib/libgcc_s.so.1',
                        exe, core], check=True, timeout=20)
        print(f'PASS: {name} loads on ARM926 with the target libc')
