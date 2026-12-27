#ifndef FLIP_GAME_FILES_H
#define FLIP_GAME_FILES_H

#include "games.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define DATA FLIP_RUN "/flip-data"
#define MOUNTED DATA ".mounted"
#define USB_LOCK FLIP_RUN "/flip-usb.lock"
#define MTP FLIP_RUN "/flip-usb.ffs"
#define AUTOSTART DATA "/.flip-autostart"
#define RECENT DATA "/.flip-recent-v1"
enum { PATH_CAP = 768, RECENT_LIMIT = 12 };

static inline bool autostart_enabled(void)
{
    struct stat st;
    return !access(MOUNTED, F_OK) && !lstat(AUTOSTART, &st) && S_ISREG(st.st_mode);
}

static inline void boot_failure(const char *phase, const char *reason)
{
    FILE *log = fopen(FLIP_RUN "/flip-boot.log", "a");
    if (!log) return;
    fprintf(log, "AUTOSTART: %s: %s\n", phase, reason);
    fclose(log);
}

static inline FILE *read_file(const char *path)
{
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return NULL;
    struct stat st;
    FILE *f = NULL;
    if (!fstat(fd, &st)) {
        if (S_ISREG(st.st_mode)) f = fdopen(fd, "r");
        else errno = EINVAL;
    }
    if (!f) close(fd);
    return f;
}

static inline bool atomic_save(const char *path, bool (*write)(FILE *, void *), void *ctx)
{
    char tmp[PATH_CAP + 32];
    int n = snprintf(tmp, sizeof tmp, "%s.XXXXXX", path);
    if (n < 0 || (size_t)n >= sizeof tmp) return false;
    int fd = mkstemp(tmp);
    if (fd < 0) return false;
    FILE *f = fdopen(fd, "w");
    bool ok = f && write(f, ctx) && !fflush(f) && !fsync(fd);
    if (f) { if (fclose(f)) ok = false; }
    else close(fd);
    if (!ok || rename(tmp, path)) {
        unlink(tmp);
        return false;
    }
    return true;
}

static inline bool lock_data(void)
{
    if (mkdir(USB_LOCK, 0700)) return false;
    if (!access(MOUNTED, F_OK) && access(MTP, F_OK)) return true;
    rmdir(USB_LOCK);
    return false;
}

// The supervisor already holds the DATA lock. Stream the journal without
// retaining the launcher's ROM catalog while RetroArch runs.
static inline bool write_recent(FILE *out, void *ctx)
{
    const char *path = ctx;
    if (fprintf(out, "%s\n", path) < 0) return false;
    FILE *old = read_file(RECENT);
    if (!old) return errno == ENOENT;
    char line[PATH_CAP];
    unsigned count = 1;
    for (unsigned i = 0; i < RECENT_LIMIT && count < RECENT_LIMIT && fgets(line, sizeof line, old); ++i) {
        char *end = strchr(line, '\n');
        if (!end) break;
        *end = 0;
        if (!strcmp(line, path)) continue;
        if (fprintf(out, "%s\n", line) < 0) break;
        ++count;
    }
    bool ok = !ferror(old) && !ferror(out);
    return !fclose(old) && ok;
}

#endif
