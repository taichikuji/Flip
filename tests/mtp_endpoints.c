/* QEMU test only. Substitute packet sockets for the four FunctionFS endpoints.
 * All storage and protocol operations stay in the shipped ARM responder. */
#include <dlfcn.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int open(const char *path, int flags, ...)
{
    if (!strncmp(path, "/dev/ffs-mtp/ep", 15)) {
        char var[] = "EP0";
        var[2] = path[15];
        return dup(atoi(getenv(var)));
    }
    int mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = va_arg(ap, int);
        va_end(ap);
    }
    int (*real_open)(const char *, int, ...) = dlsym(RTLD_NEXT, "open");
    return real_open(path, flags, mode);
}
