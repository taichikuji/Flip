// Included by the single-launch supervisor. Only the original packages have
// known data layouts. A shortcut or a renamed IPK is not an identity.
#include <zlib.h>
#include <sys/statvfs.h>

#define GMU_DIR "mnt/apps/gmu/"
#define GMU_CONF ".config/gmu/gmu.conf"
#define GMU_LIST ".local/share/gmu/playlist.m3u"
#define READER_DIR "mnt/apps/reader/.pixel_reader_store/"
#define READER_BOOKS READER_DIR "books/"
enum { STATE_LIMIT = 65536, BOOK_LIMIT = 64 };

struct ipk_state {
    const char *marker, *path, *first, *second, *base, *digest;
    off_t size;
};
static const struct ipk_state gmu = {
    DATA "/GMU.persist", DATA "/.flip-gmu-v1", GMU_CONF, GMU_LIST, GMU_DIR,
    "a632eb9ff3c465a46329983a035c20d196ac6a5309f9be03488947a045dcfd5a", 219042
};
static const struct ipk_state reader = {
    DATA "/Reader.persist", DATA "/.flip-reader-v1",
    READER_DIR "settings", READER_DIR "activity", READER_BOOKS,
    "e6129a9837b05a55d9f5aa4a1597617312244d8f8bc6ad02e25fc825df897ccb", 1273450
};
static const struct ipk_state *persistent;

static bool select_state(int fd)
{
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode)) return false;
    const struct ipk_state *app = st.st_size == gmu.size ? &gmu : &reader;
    if (st.st_size != app->size) return true;
    if (lstat(app->marker, &st)) return errno == ENOENT;
    if (!S_ISREG(st.st_mode)) return false;

    // Hash the same open descriptor the importer reads, under the USB lock.
    int p[2];
    if (pipe(p)) return false;
    pid_t pid = fork();
    if (!pid) {
        close(p[0]);
        if (dup2(fd, 0) >= 0 && dup2(p[1], 1) >= 0)
            execl("/bin/sha256sum", "sha256sum", (char *)NULL);
        _exit(1);
    }
    close(p[1]);
    char hash[64];
    ssize_t n = read(p[0], hash, sizeof hash);
    close(p[0]);
    int status;
    if (pid < 0 || waitpid(pid, &status, 0) != pid || status || n != 64 ||
        lseek(fd, 0, SEEK_SET)) return false;
    if (!memcmp(hash, app->digest, 64)) persistent = app;
    return true;
}

static bool extra_file(const struct ipk_state *app, const char *name)
{
    if (app == &reader)
        return strspn(name, "0123456789abcdef") == 32 && !strcmp(name + 32, ".address");
    // GMU's preset dialog exports into the executable's working directory.
    static const char *const presets[] = {
        "rock.m3u", "pop.m3u", "electronic.m3u", "classic.m3u", "alternative.m3u",
        "soundtrack.m3u", "chiptunes.m3u", "playlist1.m3u", "playlist2.m3u",
        "playlist3.m3u", "playlist4.m3u", "playlist5.m3u", "playlist6.m3u",
        "playlist7.m3u", "playlist8.m3u", "playlist9.m3u", "playlist10.m3u", NULL
    };
    for (unsigned i = 0; presets[i]; i++)
        if (!strcmp(name, presets[i])) return true;
    return false;
}

static bool playlist(const char *p)
{
    if (strncmp(p, "#EXTM3U\n", 8)) return false;
    for (p += 8; *p; ) {
        if (strncmp(p, "#EXTINF:", 8)) return false;
        p = strchr(p, '\n') + 1;
        if (!*p || *p == '\n') return false;
        p = strchr(p, '\n') + 1;
    }
    return true;
}

// One CRC-protected sequence of NUL-terminated name/value pairs per app.
// The same allowlist applies in both directions. Never follow a saved path.
static bool valid_state(const struct ipk_state *app, const char *name, const char *value)
{
    size_t n = strlen(value);
    if (!n) return app == &reader && !strcmp(name, app->second);
    if (value[n-1] != '\n') return false;
    size_t base = strlen(app->base);
    if (!strncmp(name, app->base, base)) {
        if (!extra_file(app, name + base)) return false;
        if (app == &gmu) return playlist(value);
        return n == 25 && !strncmp(value, "address=", 8) &&
               strspn(value + 8, "0123456789abcdef") == 16;
    }
    if (strcmp(name, app->first)) {
        if (strcmp(name, app->second)) return false;
        if (app == &gmu) return playlist(value);
    }
    for (const char *p = value; *p; ) {
        const char *end = strchr(p, '\n');
        if (*p == '=' || !memchr(p, '=', end-p)) return false;
        p = end + 1;
    }
    return true;
}

struct snapshot {
    uint32_t crc;
    char data[STATE_LIMIT];
};

static bool restore_state(const struct ipk_state *app)
{
    FILE *f = read_file(app->path);
    if (!f) return errno == ENOENT;
    struct snapshot *s = malloc(sizeof *s);
    size_t n = s ? fread(s, 1, sizeof *s, f) : 0;
    bool ok = n > sizeof s->crc && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    if (!ok) goto done;
    n -= sizeof s->crc;
    ok = crc32(0, (void *)s->data, n) == s->crc;
    unsigned count = 0;
    char *end = s->data + n;
    for (char *name = s->data; ok && name < end;) {
        char *sep = memchr(name, 0, end-name);
        char *value = sep ? sep + 1 : end;
        char *next = memchr(value, 0, end-value);
        ok = next && valid_state(app, name, value);
        if (ok && app == &reader && !strncmp(name, READER_BOOKS, sizeof READER_BOOKS - 1))
            ok = ++count <= BOOK_LIMIT;
        if (!ok) break;
        // Fresh tmpfs after link-free extraction, still running as UID 1002.
        for (char *p = name; (p = strchr(p, '/')); ++p) {
            *p = 0;
            if (mkdir(name, 0700) && errno != EEXIST) ok = false;
            *p = '/';
        }
        int fd = ok ? open(name, O_CREAT | O_EXCL | O_WRONLY, 0600) : -1;
        ok = fd >= 0 && write(fd, value, next-value) == next-value;
        if (fd >= 0 && close(fd)) ok = false;
        name = next + 1;
    }
    if (app == &gmu && (access(GMU_CONF, F_OK) || access(GMU_LIST, F_OK))) ok = false;
done:
    free(s);
    return ok;
}

// The app could have replaced any directory with a link before exiting.
static int state_dir(const char *path)
{
    int fd = open(WORK, O_DIRECTORY | O_RDONLY | O_NOFOLLOW);
    char copy[128];
    if (strlen(path) >= sizeof copy) { close(fd); return -1; }
    strcpy(copy, path);
    char *part = copy, *slash;
    while (fd >= 0 && (slash = strchr(part, '/'))) {
        *slash = 0;
        int child = openat(fd, part, O_DIRECTORY | O_RDONLY | O_NOFOLLOW);
        close(fd);
        fd = child;
        part = slash + 1;
    }
    return fd;
}

struct pending {
    struct snapshot s;
    size_t used;
};

static bool collect(struct pending *out, const struct ipk_state *app, const char *name)
{
    int dir = state_dir(name);
    if (dir < 0) return false;
    int fd = openat(dir, strrchr(name, '/') + 1, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    int error = errno;
    close(dir);
    if (fd < 0) return app == &reader && error == ENOENT;
    struct stat st;
    size_t len = strlen(name) + 1;
    bool ok = !fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_nlink == 1 &&
              !(st.st_mode & 0111) && st.st_size >= 0 && st.st_size <= STATE_LIMIT &&
              out->used + len + st.st_size + 1 <= STATE_LIMIT;
    if (ok) {
        char *p = out->s.data + out->used;
        memcpy(p, name, len);
        p += len;
        p[st.st_size] = 0;
        ok = read(fd, p, st.st_size) == st.st_size && !memchr(p, 0, st.st_size) &&
             valid_state(app, name, p);
        out->used += len + st.st_size + 1;
    }
    close(fd);
    return ok;
}

static bool commit_state(FILE *f, void *ctx)
{
    struct pending *out = ctx;
    size_t n = sizeof out->s.crc + out->used;
    out->s.crc = crc32(0, (void *)out->s.data, out->used);
    return fwrite(&out->s, 1, n, f) == n && !interrupted;
}

static bool collect_extra(struct pending *out, const struct ipk_state *app)
{
    const char *base = app->base;
    int fd = state_dir(base);
    if (fd < 0) return false;
    DIR *dir = fdopendir(fd);
    if (!dir) { close(fd); return false; }
    unsigned count = 0;
    bool ok;
    for (;;) {
        errno = 0;
        struct dirent *e = readdir(dir);
        if (!e) { ok = !errno; break; }
        if (!extra_file(app, e->d_name)) continue;
        char path[sizeof READER_BOOKS + 40];
        strcpy(path, base);
        strcat(path, e->d_name);
        ok = ++count <= BOOK_LIMIT && collect(out, app, path);
        if (!ok) break;
    }
    closedir(dir);
    return ok;
}

static bool save_state(const struct ipk_state *app)
{
    // A package can exit successfully after ignoring a full tmpfs.
    struct statvfs space;
    if (statvfs(WORK, &space) || !space.f_bavail || !space.f_favail) return false;
    struct pending *out = calloc(1, sizeof *out);
    if (!out) return false;
    bool ok = collect(out, app, app->first) && collect(out, app, app->second) &&
              collect_extra(out, app);
    if (ok && out->used) {
        int dir = open(DATA, O_DIRECTORY | O_RDONLY | O_CLOEXEC);
        ok = dir >= 0 && atomic_save(app->path, commit_state, out) && !fsync(dir);
        if (dir >= 0) close(dir);
    }
    free(out);
    return ok;
}
