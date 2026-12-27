#include "ipk.h"

#include <elf.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

enum { LIMIT = 8 * 1024 * 1024, PATH_LEN = IPK_LINK, MAX_ARGS = 16 };

static _Noreturn void fail(const char *reason)
{
    fprintf(stderr, "%s\n", reason);
    _exit(1);
}

static unsigned number(const char *p, size_t n, unsigned base)
{
    unsigned v = 0;
    size_t i = 0;
    while (i < n && p[i] == ' ') ++i;
    size_t start = i;
    for (; i < n && p[i] >= '0' && p[i] < '0' + (int)base; ++i) {
        v = v * base + (unsigned)(p[i] - '0');
        if (v > LIMIT) fail("IPK exceeds 8 MiB limit");
    }
    if (i == start) fail("Invalid archive number");
    for (; i < n; ++i)
        if (p[i] && p[i] != ' ') fail("Invalid archive number");
    return v;
}

// Seek past the control archive. Neither package hooks nor its paths are used.
static unsigned payload(int fd)
{
    struct stat st;
    char h[60];
    if (fstat(fd, &st) || st.st_size > LIMIT) fail("IPK exceeds 8 MiB limit");
    if (pread(fd, h, 8, 0) != 8 || memcmp(h, "!<arch>\n", 8)) fail("Expected ar IPK");
    off_t data = 0, pos = 8;
    unsigned length = 0;
    bool version = false, control = false;
    while (pos < st.st_size) {
        if (pread(fd, h, 60, pos) != 60 || memcmp(h + 58, "`\n", 2))
            fail("Invalid IPK header");
        pos += 60;
        unsigned n = number(h + 48, 10, 10);
        h[16] = 0;
        h[strcspn(h, " /")] = 0;
        if (!strcmp(h, "data.tar.gz") && !data) {
            data = pos;
            length = n;
        } else if (!strcmp(h, "control.tar.gz") && !control) {
            control = true;
        } else if (!strcmp(h, "debian-binary") && !version && n == 4 &&
                   pread(fd, h, 4, pos) == 4 && !memcmp(h, "2.0\n", 4)) {
            version = true;
        } else fail("Expected IPK 2.0 with data.tar.gz");
        pos += n + (n & 1);
    }
    if (!control || !version || !length || pos != st.st_size || lseek(fd, data, SEEK_SET) < 0)
        fail("Incomplete IPK");
    return length;
}

struct stream {
    z_stream z;
    unsigned remaining;
    int fd;
    bool end;
    unsigned char input[8192];
};

// Bound the whole inflated stream, including tar padding. Require the gzip
// trailer and CRC before permitting a launch, even after the tar end marker.
static bool block(struct stream *s, char buf[512])
{
    s->z.next_out = (Bytef *)buf;
    s->z.avail_out = 512;
    while (s->z.avail_out && !s->end) {
        if (!s->z.avail_in && s->remaining) {
            ssize_t n = read(s->fd, s->input, s->remaining < sizeof s->input ?
                             s->remaining : sizeof s->input);
            if (n <= 0) fail("Truncated IPK");
            s->remaining -= n;
            s->z.next_in = s->input;
            s->z.avail_in = n;
        }
        int r = inflate(&s->z, Z_NO_FLUSH);
        if (s->z.total_out > LIMIT) fail("Expanded IPK exceeds 8 MiB");
        if (r == Z_STREAM_END) {
            s->end = true;
            if (s->remaining || s->z.avail_in) fail("Extra gzip data");
        } else if (r != Z_OK) fail("Corrupt IPK gzip stream");
    }
    if (s->z.avail_out == 512) return false;
    if (s->z.avail_out) fail("Short tar block");
    return true;
}

static bool relative(const char *path)
{
    int depth = 0;
    while (true) {
        size_t n = strcspn(path, "/");
        if (!n || path[0] == '.' || ++depth > 12) return false;
        for (size_t i = 0; i < n; i++)
            if ((unsigned char)path[i] < 32 || path[i] == '\\') return false;
        if (!path[n]) return true;
        path += n + 1;
    }
}

static bool suffix(const char *s, const char *ext)
{
    return strlen(s) >= strlen(ext) && !strcmp(s + strlen(s) - strlen(ext), ext);
}

void ipk_unpack(int fd, char link[IPK_LINK])
{
    struct stream s = {.fd = fd, .remaining = payload(fd)};
    if (inflateInit2(&s.z, 31) != Z_OK) fail("Cannot start gzip");
    unsigned entries = 0, zeros = 0;
    char h[512];
    while (block(&s, h)) {
        if (!memcmp(h, (char[512]){0}, 512)) {
            ++zeros;
            continue;
        }
        if (zeros || ++entries > 512) fail("Invalid tar or over 512 entries");
        unsigned sum = number(h + 148, 8, 8);
        memset(h + 148, ' ', 8);
        for (size_t i = 0; i < sizeof h; ++i) sum -= (unsigned char)h[i];
        if (sum || h[345] || !memchr(h, 0, 100)) fail("Invalid or extended tar header");
        unsigned size = number(h + 124, 12, 8);
        bool dir = h[156] == '5';
        if ((dir && size) || (!dir && h[156] && h[156] != '0'))
            fail("Links and special entries not supported");
        if (dir && !strcmp(h, "./")) continue;
        char *name = h + (!strncmp(h, "./", 2) ? 2 : 0);
        if (dir && suffix(name, "/")) name[strlen(name) - 1] = 0;
        if (!relative(name) || (strncmp(name, "mnt/", 4) && strcmp(name, "mnt")))
            fail("Unsafe path or files outside mnt");
        // Fresh mount, single writer, explicit parents, no links or overwrites.
        if (dir) {
            if (mkdir(name, 0700)) fail("Duplicate or invalid directory");
            continue;
        }
        if (!strncmp(name, "mnt/gmenu2x/sections/", 21) && suffix(name, ".lnk")) {
            if (*link) fail("Multiple GMenu2X shortcuts");
            strcpy(link, name);
        }
        int out = open(name, O_CREAT | O_EXCL | O_WRONLY | O_NOFOLLOW, 0600);
        if (out < 0) fail("Duplicate or invalid file");
        while (size) {
            unsigned n = size > 512 ? 512 : size;
            if (!block(&s, h) || write(out, h, n) != (ssize_t)n) fail("Cannot unpack IPK");
            size -= n;
        }
        if (close(out)) fail("Cannot finish IPK file");
    }
    inflateEnd(&s.z);
    close(fd);
    if (zeros < 2 || !*link) fail("Incomplete tar or missing GMenu2X shortcut");
}

static void metadata(const char *path, char buf[4097])
{
    int fd = open(path, O_RDONLY | O_NOFOLLOW);
    ssize_t n = fd < 0 ? -1 : read(fd, buf, 4097);
    if (n <= 0 || n > 4096 || memchr(buf, 0, n)) fail("Invalid launch metadata");
    close(fd);
    buf[n] = 0;
}

static void arguments(char **args, char *params)
{
    int i = 1;
    for (char *p = strtok(params, " \t"); p; p = strtok(NULL, " \t")) {
        if (i >= MAX_ARGS || !relative(p) ||
            p[strspn(p, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-./=")])
            fail("Unsupported argument or file selector");
        args[i++] = p;
    }
    args[i] = NULL;
}

// Some shortcuts point at a first-run script. Only recognize an explicit
// sibling ./name.bin invocation. Ignore environment and never interpret shell.
static void sibling(char *name, char **args, char buf[4097])
{
    metadata(name, buf);
    strcpy(name + strlen(name) - 3, ".bin");
    char *lines = buf, *line;
    while ((line = strsep(&lines, "\r\n"))) {
        char *word;
        while ((word = strsep(&line, " \t"))) {
            if (!*word || strchr(word, '=')) continue;
            if (!strncmp(word, "./", 2) && !strcmp(word + 2, name)) {
                if (line) arguments(args, line);
                return;
            }
            break;
        }
    }
    fail("Unsupported shell wrapper");
}

static void check_elf(const char *name)
{
    int fd = open(name, O_RDONLY | O_NOFOLLOW);
    Elf32_Ehdr e;
    if (fd < 0 || read(fd, &e, sizeof e) != sizeof e ||
        memcmp(e.e_ident, "\177ELF\1\1\1", 7) || e.e_machine != EM_ARM ||
        (e.e_type != ET_EXEC && e.e_type != ET_DYN) ||
        (e.e_flags >> 24) != 5 || (e.e_flags & 0x400) ||
        e.e_phentsize != sizeof(Elf32_Phdr) || e.e_phnum > 64)
        fail("Requires ARM EABI5 soft-float ELF");
    bool found = false;
    for (unsigned i = 0; i < e.e_phnum; ++i) {
        Elf32_Phdr p;
        if (pread(fd, &p, sizeof p, e.e_phoff + i * sizeof p) != sizeof p)
            fail("Invalid ELF segments");
        if (p.p_type != PT_INTERP) continue;
        char path[sizeof "/lib/ld-musl-arm.so.1"];
        if (found || p.p_filesz != sizeof path ||
            pread(fd, path, sizeof path, p.p_offset) != sizeof path ||
            memcmp(path, "/lib/ld-musl-arm.so.1", sizeof path))
            fail("Requires /lib/ld-musl-arm.so.1");
        found = true;
    }
    if (!found) fail("Only dynamic ARM musl apps supported");
    if (fchmod(fd, 0700)) fail("Cannot activate app");
    close(fd);
}

_Noreturn void ipk_run(const char *link, bool resume_gmu)
{
    char buf[4097], wrapper[4097];
    metadata(link, buf);
    char *lines = buf, *line, *path = NULL, *params = NULL;
    while ((line = strsep(&lines, "\r\n"))) {
        if (!strncmp(line, "exec=", 5) && !path) path = line + 5;
        else if (!strncmp(line, "params=", 7) && !params) params = line + 7;
        else if (!strncmp(line, "exec=", 5) || !strncmp(line, "params=", 7))
            fail("Ambiguous shortcut");
    }
    if (!path || (strncmp(path, "/mnt/apps/", 10) && strncmp(path, "/mnt/games/", 11)) ||
        !relative(path + 1) || strlen(path) >= PATH_LEN)
        fail("Expected exec under /mnt/apps or /mnt/games");
    char *base = strrchr(path, '/');
    *base++ = 0;
    char name[PATH_LEN + 1]; // .sh may expand to .bin
    strcpy(name, base);
    if (chdir(path + 1)) fail("Missing app directory");
    char *args[MAX_ARGS + 1] = {name};
    if (suffix(name, ".sh")) {
        if (params && *params) fail("Wrapper parameters unsupported");
        sibling(name, args, wrapper);
    } else if (params) arguments(args, params);
    // The pinned wrapper only supplies -c gmu.miyoo.conf on first run.
    if (resume_gmu) args[1] = NULL;
    check_elf(name);
    char *env[] = {"PATH=/bin:/usr/bin", "HOME=/run/flip-app", "TMPDIR=/run/flip-app",
                   "SDL_VIDEODRIVER=fbcon", "SDL_FBDEV=/dev/fb0", "SDL_NOMOUSE=1",
                   "SDL_AUDIODRIVER=alsa", "LD_LIBRARY_PATH=/usr/lib/flip-miyoo", NULL};
    execve(name, args, env);
    perror("Cannot execute ARM app");
    _exit(1);
}
