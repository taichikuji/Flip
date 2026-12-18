/* Model Linux's disk and partition cache aliases without opening a device. */
#define _GNU_SOURCE
#include <fcntl.h>
#include <linux/fs.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int direct_fd = -1;
int __real_open(const char *, int, ...);
int __real_fstat(int, struct stat *);
ssize_t __real_pread(int, void *, size_t, off_t);

int __wrap_open(const char *path, int flags, ...)
{
    if (strcmp(path, "/dev/mmcblk0"))
        abort();
    int fd = __real_open(getenv("FLIP_TEST_IMAGE"), flags & ~O_DIRECT);
    if (flags & O_DIRECT)
        direct_fd = fd;
    return fd;
}

int __wrap_fstat(int fd, struct stat *st)
{
    if (__real_fstat(fd, st))
        return -1;
    st->st_mode = (st->st_mode & ~S_IFMT) | S_IFBLK;
    return 0;
}

int __wrap_ioctl(int fd, unsigned long request, ...)
{
    (void)fd;
    va_list ap;
    va_start(ap, request);
    switch (request) {
    case BLKGETSIZE64: *va_arg(ap, uint64_t *) = 2000000000; break;
    case BLKSSZGET: *va_arg(ap, int *) = 512; break;
    default: abort();
    }
    va_end(ap);
    return 0;
}

ssize_t __wrap_pread(int fd, void *buf, size_t size, off_t off)
{
    if (off == 804864 * 512L) {
        if (fd != direct_fd) {
            /* The old disk cache still sees the zero sector read before mkfs on P4. */
            memset(buf, 0, size);
            return (ssize_t)size;
        }
        if ((uintptr_t)buf % 512 || size != 4096)
            abort();
    }
    return __real_pread(fd, buf, size, off);
}
