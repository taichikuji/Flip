/* Stop a save at each boundary before replacement. The original must survive. */
#include "editor.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static enum { FULL, INTERRUPTED, SYNC, REPLACE, NORMAL } failure;
static int calls;
ssize_t __real_write(int, const void *, size_t);
ssize_t __wrap_write(int fd, const void *buf, size_t length)
{
    if (failure == INTERRUPTED) _exit(33);
    if (failure == FULL) {
        if (!calls++) return __real_write(fd, buf, 1);
        errno = ENOSPC;
        return -1;
    }
    return __real_write(fd, buf, length);
}

int __real_fsync(int);
int __wrap_fsync(int fd)
{
    if (failure == SYNC) { errno = EIO; return -1; }
    return __real_fsync(fd);
}

int __real_renameat(int, const char *, int, const char *);
int __wrap_renameat(int from, const char *src, int to, const char *dst)
{
    if (failure == REPLACE) { errno = EACCES; return -1; }
    return __real_renameat(from, src, to, dst);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    int dir = open(argv[1], O_RDONLY | O_DIRECTORY);
    int fd = openat(dir, "note.txt", O_WRONLY | O_CREAT | O_EXCL, 0644);
    assert(fd >= 0 && __real_write(fd, "original", 8) == 8 && !close(fd));
    char buf[TEXT_LIMIT+1];
    size_t n;
    for (failure = FULL; failure <= NORMAL; ++failure) {
        assert(!text_open(dir, "note.txt", buf, &n));
        assert(n == 8 && !strcmp(buf, "original"));
        if (failure == INTERRUPTED) {
            pid_t pid = fork();
            assert(pid >= 0);
            if (!pid) _exit(text_save(dir, "lost", 4));
            int status;
            assert(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 33);
        } else {
            int error = text_save(dir, "saved", 5);
            assert(error == (failure == FULL ? ENOSPC : failure == SYNC ? EIO :
                             failure == REPLACE ? EACCES : 0));
        }
    }
    assert(!text_open(dir, "note.txt", buf, &n) && !strcmp(buf, "saved"));
    assert(!fchmodat(dir, "note.txt", 0444, 0));
    assert(text_save(dir, "bad", 3) == EACCES);
    assert(!text_open(dir, "note.txt", buf, &n) && !strcmp(buf, "saved"));
    puts("PASS: partial write, full disk, interruption, sync, rename and read-only failures");
}
