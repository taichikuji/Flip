#include "settings.h"
#include "sound.h"
#include "theme.h"
#undef NDEBUG
#include <assert.h>
#include <sys/wait.h>

static bool fail_sync;
int __real_fsync(int);
int __wrap_fsync(int fd)
{
    return fail_sync ? -1 : __real_fsync(fd);
}

static void file(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    assert(f && fputs(text, f) >= 0 && !fclose(f));
}

int main(int argc, char **argv)
{
    assert(argc == 2 && !chdir(argv[1]) && !mkdir(DATA, 0755));
    file(OLD_VOLUME, "85\n");
    file(OLD_THEME, "flip\n");
    file(AUTOSTART, "");
    assert(!sound_save(10) && !autostart_enabled());
    file(MOUNTED, "");
    assert(sound_saved() == 85 && theme_load() == 1 && autostart_enabled());
    fail_sync = true;
    assert(!save_number("brightness", 7) && access(SETTINGS, F_OK));
    assert(sound_saved() == 85 && theme_load() == 1 && autostart_enabled());
    fail_sync = false;
    assert(save_number("brightness", 7) && sound_saved() == 85 && theme_load() == 1 && autostart_enabled());
    assert(save_number("autostart", 0) && !autostart_enabled());
    assert(access(OLD_VOLUME, F_OK) && access(OLD_THEME, F_OK) && access(AUTOSTART, F_OK));
    file(AUTOSTART, ""); // A downgrade recreated the marker.
    file(SETTINGS, "future=abc\nvolume=101\ntheme=ayu\nbrightness=0\n");
    assert(!autostart_enabled() && sound_saved() == SOUND_DEFAULT && theme_load() == 3);
    file(MTP, "");
    assert(!sound_save(35) && !unlink(MTP));
    fail_sync = true;
    assert(!theme_save(1) && theme_load() == 3);
    fail_sync = false;
    assert(lock_data());
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) _exit(sound_save(45) ? 1 : 0);
    int status;
    assert(waitpid(pid, &status, 0) == pid && status == 0 && !rmdir(USB_LOCK));
    for (int v = 0; v <= 100; v += 5) assert(sound_save(v) && sound_saved() == v);
    char value[VALUE_SIZE];
    assert(setting_get("future", NULL, value) && !strcmp(value, "abc") && theme_load() == 3);
    puts("PASS: launcher settings migration, independent defaults, lock, failed sync and 21 volume levels");
}
