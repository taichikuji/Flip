#include "sound.h"
#include "settings.h"

#include <fcntl.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#define MIXER "/dev/miyoo_snd"

/* Flip adds 20 steps to the pinned driver without changing its old 10-step ABI. */
#define FLIP_SND_SET_VOLUME _IOWR(0x102, 0, unsigned long)
#define FLIP_SND_GET_VOLUME _IOWR(0x103, 0, unsigned long)

static bool valid_level(int level)
{
    return level >= 0 && level <= SOUND_MAX && level % SOUND_STEP == 0;
}

static int read_level(int fd)
{
    unsigned long step = SOUND_MAX / SOUND_STEP + 1;
    return ioctl(fd, FLIP_SND_GET_VOLUME, &step) == 0 && step <= SOUND_MAX / SOUND_STEP
        ? (int)step * SOUND_STEP : -1;
}

int sound_level(void)
{
    int fd = open(MIXER, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0)
        return -1;
    int level = read_level(fd);
    close(fd);
    return level;
}

bool sound_apply(int level)
{
    if (!valid_level(level))
        return false;
    int fd = open(MIXER, O_RDWR | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0)
        return false;
    bool ok = ioctl(fd, FLIP_SND_SET_VOLUME, (unsigned long)(level / SOUND_STEP)) == 0 &&
              read_level(fd) == level;
    close(fd);
    return ok;
}

int sound_saved(void)
{
    int level = setting_number("volume", OLD_VOLUME, SOUND_DEFAULT);
    return valid_level(level) ? level : SOUND_DEFAULT;
}

bool sound_save(int level)
{
    return valid_level(level) && save_number("volume", level);
}
