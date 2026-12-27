// The pinned RetroArch frontend truncates its working copy and ignores
// fclose failures. Record a successful close of that file, not a guessed
// last setting. Only normal, unadjusted game sessions load this library.
#include "config-proof.h"
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static int workdir(void)
{
    const char *path = getenv("FLIP_GAME_WORK");
    return path ? open(path, O_RDONLY | O_DIRECTORY | O_CLOEXEC) : -1;
}

static bool clear_proof(int dir)
{
    return dir >= 0 && (!unlinkat(dir, CONFIG_WRITTEN, 0) || errno == ENOENT);
}

FILE *fopen(const char *path, const char *mode)
{
    FILE *(*real_open)(const char *, const char *) = dlsym(RTLD_NEXT, "fopen");
    if (!real_open) { errno = EIO; return NULL; }
    const char *config = getenv("FLIP_GAME_CONFIG");
    if (config && !strcmp(config, path) && (mode[0] != 'r' || strchr(mode, '+'))) {
        int dir = workdir();
        bool ok = clear_proof(dir);
        if (dir >= 0) close(dir);
        if (!ok) { errno = EIO; return NULL; }
    }
    return real_open(path, mode);
}

int fclose(FILE *stream)
{
    int (*real_close)(FILE *) = dlsym(RTLD_NEXT, "fclose");
    if (!real_close) { errno = EIO; return EOF; }
    const char *config = getenv("FLIP_GAME_CONFIG");
    int fd = fileno(stream), flags = fd < 0 ? -1 : fcntl(fd, F_GETFL);
    struct stat stream_stat, path_stat;
    bool target = config && flags >= 0 && (flags & O_ACCMODE) != O_RDONLY &&
                  !fstat(fd, &stream_stat) && !lstat(config, &path_stat) &&
                  S_ISREG(path_stat.st_mode) && stream_stat.st_dev == path_stat.st_dev &&
                  stream_stat.st_ino == path_stat.st_ino;
    if (!target) return real_close(stream);

    bool clean = !ferror(stream);
    int dir = workdir();
    bool cleared = clear_proof(dir);
    int result = real_close(stream), saved_errno = errno;
    if (!result && clean && cleared) {
        int input = open(config, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
        FILE *f = input < 0 ? NULL : fdopen(input, "r");
        struct config_proof proof;
        bool ok = f && config_proof(f, &proof);
        if (f) { if (real_close(f)) ok = false; }
        else if (input >= 0) close(input);
        if (ok) {
            int mark = openat(dir, CONFIG_WRITTEN, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
            if (mark >= 0) {
                bool written = write(mark, &proof, sizeof proof) == sizeof proof;
                if (close(mark) || !written) unlinkat(dir, CONFIG_WRITTEN, 0);
            }
        }
    }
    if (dir >= 0) close(dir);
    errno = saved_errno;
    return result;
}
