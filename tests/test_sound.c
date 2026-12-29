/* Host tests: substitute the mixer, use real files in a temporary directory. */
#include "sound.h"
#include "settings.h"
#undef NDEBUG
#include <assert.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

int menu_main(int argc, char **argv);
static int light;
int __wrap_screen_light(bool maximum) { return maximum ? 10 : light; }
bool __wrap_screen_set_light(int level) { light = level; return true; }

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
    assert(!chdir(argv[1]) && !mkdir(DATA, 0755));
    assert(!close(creat(MOUNTED, 0644)));
    int dir = open(DATA, O_RDONLY | O_DIRECTORY);
    assert(dir >= 0);
    assert(sound_saved() == SOUND_DEFAULT);
    assert(sound_level() == SOUND_DEFAULT);
    assert(sound_apply(sound_saved()) && hardware_gain == 30);
    assert(!sound_apply(-1) && !sound_apply(101) && !sound_apply(51) && hardware_gain == 30);
    assert(sound_save(65) && sound_saved() == 65);
    assert(sound_apply(sound_saved()) && hardware_gain == 39);
    assert(sound_save(100) && sound_saved() == 100);
    assert(sound_apply(sound_saved()) && hardware_gain == 60);
    assert(!sound_save(101) && sound_saved() == 100);
    assert(sound_save(0) && sound_saved() == 0);
    assert(sound_apply(sound_saved()) && hardware_gain == 0);
    assert(!unlink(SETTINGS));
    int fd = openat(dir, ".flip-volume-percent", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    assert(fd >= 0 && write(fd, "10\n9\n", 5) == 5 && close(fd) == 0);
    assert(sound_saved() == SOUND_DEFAULT);
    assert(unlinkat(dir, ".flip-volume-percent", 0) == 0);
    assert(symlinkat("/does-not-exist", dir, ".flip-volume-percent") == 0);
    assert(sound_saved() == SOUND_DEFAULT);
    assert(sound_save(65) && sound_saved() == 65);
    char *boot[] = {"flip-menu", "--init-settings", NULL};
    assert(save_number("brightness", 7));
    assert(!menu_main(2, boot) && light == 7 && sound_level() == 65);
    light = 0;
    assert(save_number("brightness", 0));
    assert(!menu_main(2, boot) && light == 5 && sound_level() == 65);
    readback_ok = false;
    assert(!sound_apply(65));
    mixer_present = false;
    assert(sound_level() == -1 && !sound_apply(65));
    close(dir);
    puts("PASS: percentage steps, persisted mute/max and failed readback");
}
