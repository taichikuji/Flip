// The pinned RetroArch frontend truncates its working copy and ignores
// fclose failures. Record a successful close of that file, not a guessed
// last setting. Only normal, unadjusted game sessions load this library.
#include "config-proof.h"
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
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

// The pinned writer opens, dumps and closes synchronously on the same thread.
static _Thread_local FILE *writer;

FILE *fopen(const char *path, const char *mode)
{
    FILE *(*real_open)(const char *, const char *) = dlsym(RTLD_NEXT, "fopen");
    if (!real_open) { errno = EIO; return NULL; }
    const char *config = getenv("FLIP_GAME_CONFIG");
    if (!config || strcmp(path, config) || (mode[0] == 'r' && !strchr(mode, '+')))
        return real_open(path, mode);

    int dir = workdir();
    bool ok = clear_proof(dir);
    if (dir >= 0) close(dir);
    if (!ok) { errno = EIO; return NULL; }
    writer = NULL;
    if (strcmp(mode, "wb")) return real_open(path, mode);
    // Read back the same open file, never a replacement at this pathname.
    writer = real_open(path, "w+b");
    return writer;
}

int fclose(FILE *stream)
{
    int (*real_close)(FILE *) = dlsym(RTLD_NEXT, "fclose");
    if (!real_close) { errno = EIO; return EOF; }
    if (stream != writer) return real_close(stream);
    writer = NULL;

    // Check writeback on the original descriptor before losing its error state.
    struct config_proof proof;
    off_t size;
    bool ok = !ferror(stream) && !fflush(stream) && (size = ftello(stream)) > 0 &&
              !fsync(fileno(stream)) && !fseek(stream, 0, SEEK_SET) &&
              config_proof(stream, &proof) && proof.bytes == (uint64_t)size;
    int result = real_close(stream);
    if (result || !ok) return EOF;

    int dir = workdir();
    if (dir >= 0) {
        int mark = openat(dir, CONFIG_WRITTEN, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (mark >= 0) {
            bool written = write(mark, &proof, sizeof proof) == sizeof proof;
            if (close(mark) || !written) unlinkat(dir, CONFIG_WRITTEN, 0);
        }
        close(dir);
    }
    return result;
}
