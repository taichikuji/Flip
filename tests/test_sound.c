/* Host tests: substitute the mixer, use real files in a temporary directory. */
#include "sound.h"
#undef NDEBUG
#include <assert.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int logical_level = 10, hardware_gain = 10;
static bool mixer_present = true, readback_ok = true;

int __real_open(const char *path, int flags, ...);
int __wrap_open(const char *path, int flags, ...)
{
    if (!strcmp(path, "/dev/miyoo_snd"))
        return mixer_present ? __real_open("/dev/null", flags) : -1;
    return __real_open(path, flags);
}

int __wrap_ioctl(int fd, unsigned long request, ...)
{
    assert(fd >= 0);
    va_list args;
    va_start(args, request);
    if (request == _IOWR(0x102, 0, unsigned long)) {
        logical_level = (int)va_arg(args, unsigned long);
        hardware_gain = 3 * logical_level;
    } else {
        assert(request == _IOWR(0x103, 0, unsigned long));
        *va_arg(args, unsigned long *) = readback_ok ? (unsigned long)logical_level : 21;
    }
    va_end(args);
    return 0;
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    int dir = open(argv[1], O_RDONLY | O_DIRECTORY);
    assert(dir >= 0);
    assert(sound_read_at(dir) == SOUND_DEFAULT);
    assert(sound_level() == SOUND_DEFAULT);
    assert(sound_apply(sound_read_at(dir)) && hardware_gain == 30);
    assert(!sound_apply(-1) && !sound_apply(101) && !sound_apply(51) && hardware_gain == 30);
    int fd = openat(dir, ".flip-volume", O_WRONLY | O_CREAT | O_EXCL, 0644);
    assert(fd >= 0 && write(fd, "6\n", 2) == 2 && close(fd) == 0);
    assert(sound_read_at(dir) == 60);
    assert(sound_apply(sound_read_at(dir)) && hardware_gain == 36);
    assert(sound_write_at(dir, 65) && sound_read_at(dir) == 65);
    assert(sound_apply(sound_read_at(dir)) && hardware_gain == 39);
    assert(sound_write_at(dir, 100) && sound_read_at(dir) == 100);
    assert(sound_apply(sound_read_at(dir)) && hardware_gain == 60);
    assert(!sound_write_at(dir, 101) && sound_read_at(dir) == 100);
    assert(sound_write_at(dir, 0) && sound_read_at(dir) == 0);
    assert(sound_apply(sound_read_at(dir)) && hardware_gain == 0);
    fd = openat(dir, ".flip-volume-percent", O_WRONLY | O_TRUNC);
    assert(fd >= 0 && write(fd, "10\n9\n", 5) == 5 && close(fd) == 0);
    assert(sound_read_at(dir) == 60); // The legacy value survives a new-format failure.
    assert(unlinkat(dir, ".flip-volume", 0) == 0);
    assert(sound_read_at(dir) == SOUND_DEFAULT);
    assert(unlinkat(dir, ".flip-volume-percent", 0) == 0);
    assert(symlinkat("/does-not-exist", dir, ".flip-volume-percent") == 0);
    assert(sound_read_at(dir) == SOUND_DEFAULT);
    assert(sound_write_at(dir, 65) && sound_read_at(dir) == 65);
    readback_ok = false;
    assert(!sound_apply(65));
    mixer_present = false;
    assert(sound_level() == -1 && !sound_apply(65));
    close(dir);
    puts("PASS: legacy gain retained, real half-steps, persisted mute/max and failed readback");
}
