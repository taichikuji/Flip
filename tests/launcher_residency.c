/* Stand-in native app for bench_launcher.py; keep production launcher code. */
#include "keypad.h"
#undef NDEBUG
#include <assert.h>
#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int keypad_open(void)
{
    int p[2];
    assert(!pipe2(p, O_CLOEXEC));
    // Leave the writer open for a controlled idle interval in the benchmark.
    if (getenv("FLIP_BENCH_IDLE")) return p[0];
    static unsigned opens;
    const int keys[] = {KEY_RIGHT, KEY_LEFTALT, KEY_LEFTALT};
    if (!opens++) for (unsigned i = 0; i < sizeof keys / sizeof *keys; ++i) {
        struct flip_event ev = {.type = EV_KEY, .value = 1, .code = keys[i]};
        assert(write(p[1], &ev, sizeof ev) == sizeof ev);
    }
    close(p[1]);
    return p[0];
}

bool __wrap_screen_open(void) { return true; }
void __wrap_screen_close(void) {}
bool __wrap_screen_launcher(unsigned a, bool b, int c, bool d, bool e)
{
    (void)a; (void)b; (void)c; (void)d; (void)e;
    return true;
}
int __real_access(const char *, int);
int __wrap_access(const char *path, int mode)
{
    return !strcmp(path, "/bin/flip-music") ? 0 : __real_access(path, mode);
}
int __wrap_execl(const char *path, const char *arg, ...)
{
    (void)path; (void)arg;
    // exec releases the fork's shared anonymous pages before sampling the
    // waiting launcher. Measure only its memory, not this stand-in's shell.
    char *args[] = {"/bin/sh", "-c",
        "cat /proc/$PPID/smaps_rollup > memory; cat /proc/$PPID/status > status; "
        "cat /proc/meminfo > meminfo; cat /proc/vmstat > vmstat; cat /proc/$PPID/stat > cpu", NULL};
    return execv(args[0], args);
}
int __real_poll(struct pollfd *, nfds_t, int);
int __wrap_poll(struct pollfd *p, nfds_t n, int ms)
{
    if (getenv("FLIP_BENCH_IDLE")) {
        FILE *f = fopen("polls", "a");
        assert(f && fprintf(f, "%d\n", ms) > 0 && !fclose(f));
    }
    return __real_poll(p, n, ms);
}
