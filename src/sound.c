#include "sound.h"

#include <fcntl.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#define MIXER "/dev/miyoo_snd"
#define DATA_DIR "/run/flip-data"
#define DATA_MARKER "/run/flip-data.mounted"
#define SOUND_FILE ".flip-volume-percent"
#define LEGACY_SOUND_FILE ".flip-volume"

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

static int data_directory(void)
{
    return access(DATA_MARKER, F_OK) == 0
        ? open(DATA_DIR, O_RDONLY | O_CLOEXEC | O_DIRECTORY | O_NOFOLLOW) : -1;
}

static int read_saved_level(int dir, const char *path)
{
    int fd = openat(dir, path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0)
        return -1;
    struct stat st;
    char value[5];
    ssize_t n = fstat(fd, &st) == 0 && S_ISREG(st.st_mode)
        ? read(fd, value, sizeof(value)) : -1;
    close(fd);
    if (n < 2 || n > 4 || value[n - 1] != '\n' || (n > 2 && value[0] == '0'))
        return -1;
    int level = 0;
    for (ssize_t i = 0; i < n - 1; ++i) {
        if (value[i] < '0' || value[i] > '9')
            return -1;
        level = level * 10 + value[i] - '0';
    }
    return level;
}

int sound_read_at(int dir)
{
    int level = read_saved_level(dir, SOUND_FILE);
    if (valid_level(level))
        return level;
    // Leave the old file readable by dev19 if the user rolls back.
    level = read_saved_level(dir, LEGACY_SOUND_FILE);
    return level >= 0 && level <= 10 ? level * 10 : SOUND_DEFAULT;
}

int sound_saved(void)
{
    int dir = data_directory();
    if (dir < 0)
        return SOUND_DEFAULT;
    int level = sound_read_at(dir);
    close(dir);
    return level;
}

bool sound_write_at(int dir, int level)
{
    if (!valid_level(level))
        return false;
    char temporary[48];
    snprintf(temporary, sizeof(temporary), SOUND_FILE ".%ld.tmp", (long)getpid());
    int fd = openat(dir, temporary, O_WRONLY | O_CLOEXEC | O_CREAT | O_EXCL, 0644);
    if (fd < 0)
        return false;
    bool ok = dprintf(fd, "%d\n", level) > 0 && fsync(fd) == 0;
    if (close(fd) < 0)
        ok = false;
    // Keep the last complete value even if power is lost while writing.
    if (ok && renameat(dir, temporary, dir, SOUND_FILE) == 0) {
        if (fsync(dir) != 0)
            sync();
        return true;
    }
    unlinkat(dir, temporary, 0);
    return false;
}

bool sound_save(int level)
{
    int dir = data_directory();
    if (dir < 0)
        return false;
    bool ok = sound_write_at(dir, level);
    close(dir);
    return ok;
}
