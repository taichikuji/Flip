#include "editor.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

// One open document. Keep the original bytes for a final conflict check.
// VFAT timestamps alone can't distinguish two quick same-size edits.
static char filename[256], original[TEXT_LIMIT];
static struct stat opened;

bool text_name(const char *name)
{
    static const char *const types[] = {
        ".txt", ".md", ".ini", ".cfg", ".conf", ".log", ".csv", ".m3u", ".sh"
    };
    const char *suffix = strrchr(name, '.');
    if (!suffix) return true;
    for (size_t i = 0; i < sizeof types / sizeof *types; ++i)
        if (!strcasecmp(suffix, types[i])) return true;
    return false;
}

int text_open(int dir, const char *name, char *buffer, size_t *length)
{
    if (!*name || *name == '.' || strchr(name, '/') || strlen(name) >= sizeof filename ||
        !text_name(name)) return ENOTSUP;
    int fd = openat(dir, name, O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC | O_RDONLY);
    if (fd < 0) return errno;
    int error = 0;
    struct stat st;
    if (fstat(fd, &st)) error = errno;
    else if (!S_ISREG(st.st_mode)) error = ENOTSUP;
    else if (st.st_size > TEXT_LIMIT) error = EFBIG;
    else {
        ssize_t n = read(fd, buffer, TEXT_LIMIT + 1);
        if (n < 0) error = errno;
        else if (n != st.st_size) error = ESTALE;
        else {
            for (ssize_t i = 0; i < n; ++i)
                if (buffer[i] != '\n' && (buffer[i] < 32 || (unsigned char)buffer[i] > 126))
                    error = EILSEQ;
            if (!error) {
                opened = st;
                strcpy(filename, name);
                memcpy(original, buffer, n);
                buffer[n] = 0;
                *length = n;
            }
        }
    }
    close(fd);
    return error;
}

static int check_original(int dir)
{
    // Require write permission even when directory permissions allow replacement.
    int fd = openat(dir, filename, O_RDWR | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW);
    if (fd < 0) return errno;
    struct stat current;
    int error = 0;
    if (fstat(fd, &current)) error = errno;
    else if (current.st_dev != opened.st_dev || current.st_ino != opened.st_ino ||
             current.st_size != opened.st_size || !S_ISREG(current.st_mode)) error = ESTALE;
    char data[512];
    for (off_t pos = 0; !error && pos < opened.st_size;) {
        ssize_t n = read(fd, data, sizeof data);
        if (n < 0) error = errno;
        else if (!n || n > opened.st_size - pos || memcmp(data, original + pos, n)) error = ESTALE;
        else pos += n;
    }
    close(fd);
    return error;
}

int text_save(int dir, const char *buffer, size_t length)
{
    if (length > TEXT_LIMIT) return EFBIG;
    char temp[48];
    int fd = -1;
    for (unsigned i = 0; i < 16; ++i) {
        snprintf(temp, sizeof temp, ".edit-%ld-%u", (long)getpid(), i);
        fd = openat(dir, temp, O_WRONLY | O_CLOEXEC | O_NOFOLLOW | O_CREAT | O_EXCL, 0664);
        if (fd >= 0 || errno != EEXIST) break;
    }
    if (fd < 0) return errno;
    int error = 0;
    for (size_t pos = 0; pos < length;) {
        ssize_t n = write(fd, buffer + pos, length - pos);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { error = n ? errno : EIO; break; }
        pos += n;
    }
    if (!error && fsync(fd)) error = errno;
    if (close(fd) && !error) error = errno;
    if (!error) error = check_original(dir);
    // Commit only a fully written sibling. The caller separately reports a
    // directory sync failure after this point, when the new file is visible.
    if (!error && renameat(dir, temp, dir, filename)) error = errno;
    if (error) unlinkat(dir, temp, 0);
    return error;
}

size_t text_vertical(const char *text, size_t cursor, bool down)
{
    size_t prev = 0, start = 0, next;
    while ((next = text_next_line(text, start)) <= cursor) {
        prev = start;
        start = next;
    }
    if (down && next == (size_t)-1) return strlen(text);
    if (!down && !start) return 0;
    size_t target = down ? next : prev;
    size_t end = text_next_line(text, target);
    size_t pos = target + cursor - start;
    if (end == (size_t)-1) return pos > strlen(text) ? strlen(text) : pos;
    return pos >= end ? end - 1 : pos;
}
