#include "keypad.h"

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

int keypad_open(void)
{
    for (unsigned i = 0; i < 32; ++i) {
        char path[32], name[64] = {0};
        snprintf(path, sizeof(path), "/dev/input/event%u", i);
        int fd = open(path, O_RDONLY | O_CLOEXEC);
        if (fd < 0)
            continue;
        if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) >= 0
            && strcmp(name, "miyoo_keypad") == 0)
            return fd;
        close(fd);
    }
    return -1;
}
