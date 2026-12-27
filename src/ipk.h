#ifndef FLIP_IPK_H
#define FLIP_IPK_H

#include <stdbool.h>

// Caller has already dropped privileges and entered a fresh private tmpfs.
enum { IPK_LINK = 101 };
void ipk_unpack(int fd, char link[IPK_LINK]);
_Noreturn void ipk_run(const char *link, bool resume_gmu);

#endif
