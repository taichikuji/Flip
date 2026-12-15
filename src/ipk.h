#ifndef FLIP_IPK_H
#define FLIP_IPK_H

// Caller has already dropped privileges and entered a fresh private tmpfs.
_Noreturn void ipk_run(int fd);

#endif
