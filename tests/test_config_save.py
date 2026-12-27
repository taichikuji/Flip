"""Exercise the actual preload with successful, failed and interrupted stdio writes."""
import os
from pathlib import Path
import resource
import subprocess as sp
import sys
import tempfile

src = Path(__file__).resolve().parents[1] / "src"
arm = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else None
cc = ["zig", "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s"] if arm else ["gcc"]
with tempfile.TemporaryDirectory() as work:
    work = Path(work)
    lib = work / "config-save.so"
    writer = work / "writer"
    config = work / ".flip-session.cfg"
    marker = work / "config-written"
    sp.run([*cc, "-Wall", "-Wextra", "-Werror", "-Os", "-shared", "-fPIC",
            src / "config-save.c", "-ldl", "-o", lib], check=True)
    sp.run([*cc, *(["-dynamic"] if arm else []), "-Wall", "-Wextra", "-Werror", "-Os", "-x", "c", "-", "-o", writer],
           input=r'''#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    signal(SIGXFSZ, SIG_IGN);
    FILE *f = fopen(argv[1], !strcmp(argv[2], "reopen") ? "r+" : "wb");
    if (!f) return 3;
    if (!strcmp(argv[2], "reopen")) return fclose(f);
    if (!strcmp(argv[2], "unbuffered")) setvbuf(f, NULL, _IONBF, 0);
    for (int i = 0; i < 32; ++i) fprintf(f, "key%d = \"value\"\n", i);
    if (!strcmp(argv[2], "interrupt")) _exit(0);
    if (!strcmp(argv[2], "truncate") && (fflush(f) || ftruncate(fileno(f), 15))) return 4;
    int bad = ferror(f);
    return fclose(f) || bad;
}
''', text=True, check=True)
    env = dict(os.environ, FLIP_GAME_CONFIG=str(config), FLIP_GAME_WORK=str(work))
    command = [writer]
    if arm:
        command = ["qemu-arm", "-cpu", "arm926", "-L", arm, "-E", f"LD_PRELOAD={lib}", writer]
    else:
        env["LD_PRELOAD"] = str(lib)

    def run(mode="normal", path=config, limited=False):
        def limit():
            resource.setrlimit(resource.RLIMIT_FSIZE, (64, 64))
        return sp.run([*command, path, mode], env=env, preexec_fn=limit if limited else None,
                      timeout=5).returncode

    assert run(path=work / "unrelated") == 0 and not marker.exists()
    assert run() == 0 and marker.stat().st_size == 16
    full = config.read_bytes()
    assert run(limited=True) != 0 and not marker.exists() and 0 < config.stat().st_size < len(full)
    assert run("reopen") == 0 and not marker.exists()  # A new handle cannot certify the failed write.
    assert run() == 0 and marker.exists()
    assert run("truncate") != 0 and not marker.exists()
    assert run() == 0 and marker.exists()
    assert run("unbuffered", limited=True) != 0 and not marker.exists()
    assert run() == 0 and marker.exists()
    assert run("interrupt") == 0 and not marker.exists()
    assert run() == 0 and marker.stat().st_size == 16 and config.read_bytes() == full
print(f"PASS: {'ARM926' if arm else 'host'} fopen/fclose proof; buffered/unbuffered short writes and interruption rejected")
