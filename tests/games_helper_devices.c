/* Simulate device grants and mounts; keep real fork/exec, lock and subreaper. */
#include "keypad.h"
#include "cpu-clock-rates.h"
#include <errno.h>
#include <stdlib.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdbool.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <termios.h>
#include <unistd.h>

static int dropped;
uid_t __wrap_getuid(void) { return dropped ? 1002 : 0; }
gid_t __wrap_getgid(void) { return dropped ? 1002 : 0; }
int __wrap_setuid(uid_t id)
{
    if (getenv("STALL_BEFORE_EXEC")) sleep(18);
    dropped = id == 1002;
    return dropped ? 0 : -1;
}
int __wrap_setgid(gid_t id) { return id == 1002 ? 0 : -1; }
int __wrap_setgroups(size_t n, const gid_t *ids) { return n == 0 || (n == 1 && *ids == 1001) ? 0 : -1; }
int __wrap_setrlimit(int resource, const struct rlimit *limit)
{
    // The UID is simulated above; do not apply its process limit to the host
    // test runner's real UID, which can own many unrelated Cloud processes.
    return resource == RLIMIT_NPROC && limit->rlim_cur == 32 && limit->rlim_max == 32 ? 0 : -1;
}
int keypad_open(void) { return open("/dev/zero", O_RDONLY | O_CLOEXEC); }
int __wrap_tcgetattr(int fd, struct termios *x) { (void)fd; memset(x, 0, sizeof *x); return 0; }
int __wrap_tcsetattr(int fd, int action, const struct termios *x)
{ (void)fd; (void)action; (void)x; return 0; }
int __wrap_ioctl(int fd, unsigned long req, ...)
{ (void)fd; (void)req; return 0; }
int __wrap_mount(const char *src, const char *target, const char *fs, unsigned long f, const void *data)
{ (void)src; (void)target; (void)fs; (void)f; (void)data; return 0; }
int __wrap_umount2(const char *p, int flags) {
    (void)p; (void)flags;
    if (getenv("FAIL_UNMOUNT")) { errno = EBUSY; return -1; }
    return 0;
}
int __wrap_chmod(const char *p, mode_t mode) { (void)p; (void)mode; return 0; }
int __wrap_chown(const char *p, uid_t u, gid_t g) { (void)p; (void)u; (void)g; return 0; }

int __real_open(const char *, int, ...);
ssize_t __real_write(int, const void *, size_t);
static int clock_fd = -1;
static bool clock_boosted;

ssize_t __wrap_write(int fd, const void *buf, size_t count)
{
    if (fd == clock_fd) {
        const char *fault = getenv("CLOCK_FAULT");
        if (count == 4 && !memcmp(buf, "720\n", 4)) {
            clock_boosted = true;
            if (fault && !strcmp(fault, "partial-set")) {
                if (__real_write(fd, buf, count) != (ssize_t)count) return -1;
                errno = EIO;
                return -1;
            }
        } else if (count == 2 && !memcmp(buf, "0\n", 2) && fault) {
            if (!strcmp(fault, "stale-lease") ||
                (clock_boosted && !strcmp(fault, "restore-once"))) {
                clock_boosted = false;
                errno = EIO;
                return -1;
            }
        }
        // Model the sysfs store, not an ordinary file with trailing bytes.
        return ftruncate(fd, 0) ? -1 : __real_write(fd, buf, count);
    }
    return __real_write(fd, buf, count);
}

int __wrap_open(const char *p, int flags, ...)
{
    if (!strcmp(p, "/dev/fb0")) return __real_open("/dev/zero", flags);
    if (flags & O_CREAT) {
        va_list args;
        va_start(args, flags);
        mode_t mode = va_arg(args, int);
        va_end(args);
        return __real_open(p, flags, mode);
    }
    int fd = __real_open(p, flags);
    clock_fd = !strcmp(p, FLIP_CPU_CLOCK_RATE) ? fd : -1;
    return fd;
}

#ifdef FLIP_ARM_TEST
/* Musl's ARM time64 declaration redirects stat to this ELF symbol. */
int __wrap_stat(const char *, struct stat *) __asm__("__stat_time64");
#else
int __real_stat(const char *, struct stat *);
#endif
int __wrap_stat(const char *p, struct stat *st)
{
    const char *path = !strncmp(p, "/dev/", 5) ? "/dev/zero" : p;
#ifdef FLIP_ARM_TEST
    return fstatat(AT_FDCWD, path, st, 0);
#else
    return __real_stat(path, st);
#endif
}
