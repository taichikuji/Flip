/* FLIPDATA stays noexec; a selected script is read by an unprivileged shell. */
#include "apps.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static bool valid_name(const char *name)
{
    size_t len = strlen(name);
    if (len <= 3 || len >= APP_NAME || strcmp(name + len - 3, ".sh"))
        return false;
    for (size_t i = 0; i < len - 3; ++i) {
        char c = name[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-'))
            return false;
    }
    return true;
}

static int name_order(const void *a, const void *b)
{
    return strcmp(a, b);
}

size_t apps_scan(int folder, char names[APP_LIMIT][APP_NAME])
{
    int fd = openat(folder, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0)
        return 0;
    DIR *dir = fdopendir(fd);
    if (!dir) {
        close(fd);
        return 0;
    }
    size_t n = 0;
    for (struct dirent *entry; n < APP_LIMIT && (entry = readdir(dir));) {
        struct stat st;
        if (valid_name(entry->d_name) &&
            !fstatat(folder, entry->d_name, &st, AT_SYMLINK_NOFOLLOW) && S_ISREG(st.st_mode))
            strcpy(names[n++], entry->d_name);
    }
    closedir(dir);
    qsort(names, n, APP_NAME, name_order);
    return n;
}

int app_run(int folder, const char *name)
{
    if (!valid_name(name))
        return 1;
    int fd = openat(folder, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return 1;
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode)) {
        close(fd);
        return 1;
    }

    pid_t pid = fork();
    if (pid == 0) {
        // Pass a checked open file, not a command line or a path to reopen.
        const uid_t app_uid = 1000;
        if (fchdir(folder) || setgroups(0, NULL) || setgid(app_uid) ||
            setuid(app_uid) || getuid() != app_uid || geteuid() != app_uid ||
            getgid() != app_uid || getegid() != app_uid ||
            prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) || dup2(fd, STDIN_FILENO) < 0)
            _exit(126);
        if (fd != STDIN_FILENO)
            close(fd);
        if (fcntl(STDIN_FILENO, F_SETFD, 0) < 0)
            _exit(126);
        char *const argv[] = {"sh", "-s", NULL};
        char *const env[] = {"PATH=/bin:/usr/bin", "HOME=/tmp", NULL};
        execve("/bin/sh", argv, env);
        _exit(127);
    }
    close(fd);
    if (pid < 0)
        return 1;
    int status;
    pid_t result;
    do {
        result = waitpid(pid, &status, 0);
    } while (result < 0 && errno == EINTR);
    return result != pid || !WIFEXITED(status) || WEXITSTATUS(status) != 0;
}
