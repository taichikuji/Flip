#define _POSIX_C_SOURCE 200809L
#include "game-files.h"
#include "explorer.h"
#include "keypad.h"
#include "screen.h"
#include "launch-config.h"
#include "cpu-clock-rates.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define GENERATION FLIP_RUN "/flip-games.rescan"
#define CACHE DATA "/.flip-games-v1"
#define CONFIG DATA "/Config"
#define PROFILES CONFIG "/Games.ini"
#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)
enum { ROM_LIMIT = 4096, PACK_LIMIT = 24, DEPTH = 12 };

enum { SYSTEM_COUNT = 72 };
static struct system {
    const char *id, *title, *cores, *unique;
    bool folder_only;
    unsigned char display;
} systems[SYSTEM_COUNT];
static char console_data[8192];
static int system_count;

struct core { char id[32], title[64], formats[192]; };
// Cache the basename offset once, keeping the ARM catalog at eight bytes per ROM.
struct rom { char *path; unsigned short sys, name; };
enum { DISPLAY_DEFAULT, DISPLAY_KEEP, DISPLAY_FILL, DISPLAY_PIXEL, DISPLAY_MIX, DISPLAY_SOFT };
static const char *const aspect_keys[] = {"default", "keep", "fill", "pixel", "mix", "soft"};
struct profile {
    char core[32], bios[NAME_SIZE];
    int aspect; // -1: inherit
    bool read_error;
};
struct games {
    struct core cores[72];
    unsigned ncores;
    struct rom *roms;
    unsigned short start[SYSTEM_COUNT + 1]; // offsets in the sorted catalog (at most ROM_LIMIT)
    unsigned nroms, index, option, choices[72], npacks;
    unsigned home_first, list_first_row;
    unsigned recent[RECENT_LIMIT], nrecent; // indices into the existing catalog
    bool recent_view;
    int charge;
    bool charging;
    int sys; // -1: system list
    bool editing, system_options;
    pid_t scanner;
    struct timespec generation;
    bool refresh;
    char *resume;
    struct profile draft;
    int draft_cpu; // -1: leave the shared core clock unchanged
    char packs[PACK_LIMIT][NAME_SIZE];
    const char *notice;
    char detail[128];
};

static bool component(const char *s, size_t n)
{
    if (!n || n >= NAME_SIZE || *s == '.') return false;
    for (size_t i = 0; i < n; ++i)
        if ((unsigned char)s[i] < 32 || s[i] == '#' || s[i] == '"' ||
            s[i] == '\\' || s[i] == '/') return false;
    return true;
}

static bool relative(const char *path)
{
    if (strlen(path) >= PATH_CAP) return false;
    do {
        size_t n = strcspn(path, "/");
        if (!component(path, n)) return false;
        path += n;
    } while (*path && *path++);
    return path[-1] != '/';
}

static bool token(const char *list, const char *s)
{
    size_t n = strlen(s);
    while (*list) {
        size_t len = strcspn(list, "|");
        if (len == n && !strncasecmp(list, s, n)) return true;
        list += len;
        if (*list) ++list;
    }
    return false;
}

static const char *ext(const char *p)
{
    const char *name = strrchr(p, '/');
    const char *dot = strrchr(name ? name + 1 : p, '.');
    return dot ? dot + 1 : "";
}

static bool core_matches(const struct core *core, const char *suffix)
{
    return strcmp(core->formats, "-") &&
           (token(core->formats, suffix) || !strcmp(core->formats, "*") || token(core->formats, "*"));
}

static int core_index(const struct games *g, const char *id)
{
    for (unsigned i = 0; i < g->ncores; ++i)
        if (!strcmp(id, g->cores[i].id)) return i;
    return -1;
}

static unsigned cores_for(const struct games *g, int sys, const char *path, unsigned *out)
{
    unsigned n = 0;
    const char *p = systems[sys].cores;
    while (*p) {
        size_t len = strcspn(p, "|");
        char id[32];
        snprintf(id, sizeof id, "%.*s", (int)len, p);
        int i = core_index(g, id);
        if (i >= 0 && (!path || core_matches(&g->cores[i], ext(path)))) {
            if (!out) return 1;
            out[n++] = i;
        }
        p += len;
        if (*p) ++p;
    }
    return n;
}

static int identify(const struct games *g, const char *path)
{
    const char *suffix = ext(path);
    if (!*suffix) return -1;
    // Declared unique formats win over folder names and cross-core extensions.
    for (int i = 0; i < system_count; ++i)
        if (token(systems[i].unique, suffix))
            return cores_for(g, i, path, NULL) ? i : -1;
    // Explicit system folders disambiguate .bin, .zip and disc images.
    const char *slash = strchr(path, '/');
    if (slash) {
        char top[NAME_SIZE];
        snprintf(top, sizeof top, "%.*s", (int)(slash - path), path);
        for (int s = 0; s < system_count; ++s)
            if (!strcasecmp(top, systems[s].id))
                return cores_for(g, s, path, NULL) ? s : -1;
    }
    if (token("bin|rom|zip|cue|chd|iso|img|m3u|dsk|exe|png|game|sgb", suffix)) return -1;
    int match = -1;
    for (int s = 0; s < system_count; ++s) {
        if (systems[s].folder_only || !cores_for(g, s, path, NULL)) continue;
        if (match >= 0) return -1;
        match = s;
    }
    return match;
}

// A CUE hides only its own BIN tracks, and only if all FILE entries resolve.
enum { CUE_SIZE = 64 * 1024, TRACK_LIMIT = 256 };
struct tracks { char *name[TRACK_LIMIT]; unsigned count; };

static bool has_track(const struct tracks *tracks, const char *name)
{
    for (unsigned i = 0; i < tracks->count; ++i)
        if (!strcasecmp(tracks->name[i], name)) return true;
    return false;
}

static void cue_tracks(int dir, const char *cue, struct tracks *tracks)
{
    int fd = openat(dir, cue, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return;
    struct stat st;
    FILE *f = !fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size <= CUE_SIZE ?
              fdopen(fd, "r") : NULL;
    if (!f) { close(fd); return; }

    unsigned before = tracks->count;
    char line[2 * NAME_SIZE];
    bool complete = true, first = true, need_track = false, have_file = false;
    size_t bytes = 0;
    while (fgets(line, sizeof line, f)) {
        bytes += strlen(line);
        if (bytes > CUE_SIZE || (!strchr(line, '\n') && !feof(f))) {
            complete = false;
            break;
        }
        char *p = line;
        if (first && !strncmp(p, "\xef\xbb\xbf", 3)) p += 3;
        first = false;
        p += strspn(p, " \t");
        if (!strncasecmp(p, "TRACK", 5) && (p[5] == ' ' || p[5] == '\t')) {
            if (!have_file) { complete = false; break; }
            need_track = false;
            continue;
        }
        if (strncasecmp(p, "FILE", 4) || (p[4] != ' ' && p[4] != '\t')) continue;
        if (need_track) { complete = false; break; }
        need_track = have_file = true;
        p += 4;
        p += strspn(p, " \t");
        bool quoted = *p == '"';
        char *end = quoted ? strchr(++p, '"') : p + strcspn(p, " \t\r\n");
        if (!end || (end[quoted] != ' ' && end[quoted] != '\t')) {
            complete = false;
            break;
        }
        const char *type = end + quoted;
        type += strspn(type, " \t");
        if (!*type || *type == '\r' || *type == '\n') {
            complete = false;
            break;
        }
        *end = 0;
        while (!strncmp(p, "./", 2) || !strncmp(p, ".\\", 2)) p += 2;
        if (!component(p, strlen(p)) ||
            fstatat(dir, p, &st, AT_SYMLINK_NOFOLLOW) || !S_ISREG(st.st_mode) ||
            !st.st_size || !strcasecmp(p, cue)) {
            complete = false;
            break;
        }
        if (strcasecmp(ext(p), "bin") || has_track(tracks, p)) continue;
        if (tracks->count == TRACK_LIMIT || !(tracks->name[tracks->count] = strdup(p))) {
            complete = false;
            break;
        }
        ++tracks->count;
    }
    if (!complete || need_track || ferror(f) || ftell(f) != (long)bytes)
        while (tracks->count > before) free(tracks->name[--tracks->count]);
    fclose(f);
}

static bool walk(const struct games *g, int fd, char path[PATH_CAP], size_t off,
                 unsigned depth, unsigned *count, FILE *out)
{
    DIR *dir = fdopendir(fd);
    if (!dir) { close(fd); return false; }
    struct tracks tracks = {0};
    for (struct dirent *e; (e = readdir(dir));) {
        size_t n = strlen(e->d_name);
        if (strcasecmp(ext(e->d_name), "cue") || !component(e->d_name, n) ||
            off + n + 2 >= PATH_CAP) continue;
        memcpy(path + off, e->d_name, n + 1);
        if (identify(g, path) >= 0) cue_tracks(fd, e->d_name, &tracks);
    }
    rewinddir(dir);
    bool ok = true;
    const char *last_suffix = NULL;
    int sys = -1;
    while (*count < ROM_LIMIT) {
        errno = 0;
        struct dirent *e = readdir(dir);
        if (!e) { ok = !errno; break; }
        size_t n = strlen(e->d_name);
        if (!component(e->d_name, n) || off + n + 2 >= PATH_CAP) continue;
        struct stat st;
        if (fstatat(fd, e->d_name, &st, AT_SYMLINK_NOFOLLOW)) continue;
        if (S_ISDIR(st.st_mode) && depth < DEPTH) {
            int sub = openat(fd, e->d_name, DIR_FLAGS);
            if (sub < 0) { ok = false; break; }
            last_suffix = NULL;
            memcpy(path + off, e->d_name, n);
            path[off + n] = '/';
            if (!walk(g, sub, path, off + n + 1, depth + 1, count, out)) {
                ok = false;
                break;
            }
        } else if (S_ISREG(st.st_mode) && st.st_size > 0 && !has_track(&tracks, e->d_name)) {
            // Within one directory only the suffix affects identification.
            bool same = last_suffix && !strcmp(last_suffix, ext(e->d_name));
            memcpy(path + off, e->d_name, n + 1);
            last_suffix = ext(path + off);
            if (!same) sys = identify(g, path);
            if (sys >= 0) {
                if (fprintf(out, "%s\t%s\n", systems[sys].id, path) < 0) { ok = false; break; }
                ++*count;
            }
        }
    }
    while (tracks.count) free(tracks.name[--tracks.count]);
    closedir(dir);
    return ok;
}

static bool scan(FILE *out, void *ctx)
{
    int fd = open(DATA "/ROMs", DIR_FLAGS);
    if (fd < 0) return errno == ENOENT;
    const struct games *g = ctx;
    // The scan worker already holds the DATA/MTP lock. Leave existing paths alone.
    for (int i = 0; i < system_count; ++i)
        if (cores_for(g, i, NULL, NULL)) (void)mkdirat(fd, systems[i].id, 0775);
    unsigned count = 0;
    char path[PATH_CAP];
    return walk(g, fd, path, 0, 0, &count, out);
}

static int compare_rom(const void *p, const void *q)
{
    const struct rom *a = p, *b = q;
    if (a->sys != b->sys) return a->sys - b->sys;
    int cmp = strcasecmp(a->path + a->name, b->path + b->name);
    return cmp ? cmp : strcmp(a->path, b->path);
}

static void restore(struct games *g)
{
    if (!g->resume) return;
    for (unsigned i = 0; i < g->nroms; ++i)
        if (!strcmp(g->resume, g->roms[i].path)) {
            g->sys = g->roms[i].sys;
            if (g->recent_view) {
                g->index = 0;
                while (g->index < g->nrecent && g->recent[g->index] != i) ++g->index;
                if (g->index == g->nrecent) g->index = 0;
                free(g->resume);
                g->resume = NULL;
                return;
            }
            g->index = i - g->start[g->sys];
            free(g->resume);
            g->resume = NULL;
            return;
        }
}

// A bounded path journal, never a second ROM scan or catalog.
static void load_recent(struct games *g)
{
    g->nrecent = 0;
    if (access(MOUNTED, F_OK)) return;
    FILE *f = read_file(RECENT);
    if (!f) return;
    char path[PATH_CAP];
    unsigned lines = 0;
    while (lines++ < RECENT_LIMIT && fgets(path, sizeof path, f)) {
        char *end = strchr(path, '\n');
        if (!end) break;
        *end = 0;
        for (unsigned i = 0; i < g->nroms; ++i) {
            if (strcmp(path, g->roms[i].path)) continue;
            char full[sizeof DATA + 6 + PATH_CAP];
            snprintf(full, sizeof full, DATA "/ROMs/%s", path);
            struct stat st;
            if (stat(full, &st) || !S_ISREG(st.st_mode)) break;
            bool duplicate = false;
            for (unsigned j = 0; j < g->nrecent; ++j)
                if (g->recent[j] == i) duplicate = true;
            if (!duplicate) g->recent[g->nrecent++] = i;
            break;
        }
    }
    if (ferror(f)) g->nrecent = 0;
    fclose(f);
}

static const char *selected(const struct games *g);

static void clear_catalog(struct games *g, const char *keep)
{
    for (unsigned i = 0; i < g->nroms; ++i) {
        char *path = g->roms[i].path;
        if (path == keep && !g->resume) g->resume = path;
        else free(path);
    }
    g->nroms = g->nrecent = 0;
    memset(g->start, 0, sizeof g->start);
}

static void load_cache(struct games *g)
{
    FILE *f = read_file(CACHE);
    if (!f) {
        if (errno != ENOENT) g->notice = "CANNOT READ ROM CACHE";
        return;
    }
    clear_catalog(g, selected(g));
    const char *error = NULL;
    char line[PATH_CAP + 32];
    while (g->nroms < ROM_LIMIT && fgets(line, sizeof line, f)) {
        char *end = strchr(line, '\n'), *path = strchr(line, '\t');
        if (!end) {
            int c;
            while ((c = fgetc(f)) != EOF && c != '\n') {}
            continue;
        }
        if (!path || path >= end) continue;
        *end = *path++ = 0;
        if (!relative(path)) continue;
        int s = 0;
        while (s < system_count && strcmp(line, systems[s].id)) ++s;
        if (s == system_count) continue;
        const char *slash = strrchr(path, '/');
        const char *name = slash ? slash + 1 : path;
        // Core support depends only on system and suffix. Reuse a positive
        // match within this load, after validating every path independently.
        const struct rom *prev = g->nroms ? &g->roms[g->nroms - 1] : NULL;
        bool same = prev && prev->sys == s && !strcmp(ext(prev->path + prev->name), ext(name));
        if (!same && !cores_for(g, s, path, NULL)) continue;
        char *copy = strdup(path);
        if (!copy) { error = "NOT ENOUGH MEMORY"; break; }
        g->roms[g->nroms++] = (struct rom){copy, s, name - path};
        ++g->start[s + 1];
    }
    if (ferror(f)) error = "CANNOT READ ROM CACHE";
    fclose(f);
    if (error) {
        clear_catalog(g, NULL);
        g->notice = error;
        return;
    }
    qsort(g->roms, g->nroms, sizeof *g->roms, compare_rom);
    for (int s = 0; s < system_count; ++s) g->start[s + 1] += g->start[s];
    load_recent(g);
    restore(g);
}

static int display_mode(const char *key, int fallback)
{
    for (int i = DISPLAY_DEFAULT; i <= DISPLAY_SOFT; ++i)
        if (!strcmp(key, aspect_keys[i])) return i;
    return fallback;
}

static void games_autostart(struct games *g);

struct games *games_open(bool boot)
{
    struct games *g = calloc(1, sizeof *g);
    if (!g) return NULL;
    g->sys = -1;
    g->charge = -1;
    g->refresh = true;
    system_count = 0;
    FILE *f = read_file(FLIP_LIBRETRO "/consoles");
    if (f) {
        size_t n = fread(console_data, 1, sizeof console_data - 1, f);
        bool read_all = !ferror(f) && fgetc(f) == EOF;
        fclose(f);
        console_data[n] = 0;
        char *lines;
        for (char *line = read_all ? strtok_r(console_data, "\r\n", &lines) : NULL;
             line && system_count < SYSTEM_COUNT; line = strtok_r(NULL, "\r\n", &lines)) {
            if (*line == '#') continue;
            char *fields;
            char *id = strtok_r(line, "\t", &fields);
            char *title = strtok_r(NULL, "\t", &fields);
            char *cores = strtok_r(NULL, "\t", &fields);
            char *unique = strtok_r(NULL, "\t", &fields);
            char *mode = strtok_r(NULL, "\t", &fields);
            if (!id || !title || !cores || !unique || !mode ||
                (strcmp(mode, "auto") && strcmp(mode, "folder"))) continue;
            char *display = strtok_r(NULL, "\t", &fields);
            systems[system_count++] = (struct system){id, title, cores, unique, !strcmp(mode, "folder"),
                display ? display_mode(display, DISPLAY_DEFAULT) : DISPLAY_DEFAULT};
        }
    }
    f = read_file(FLIP_LIBRETRO "/systems");
    if (f) {
        while (g->ncores < sizeof g->cores / sizeof *g->cores) {
            struct core *c = &g->cores[g->ncores];
            if (fscanf(f, "%31[a-z0-9_]\t%63[^\t\n]\t%191s ", c->id, c->title, c->formats) != 3)
                break;
            ++g->ncores;
        }
        fclose(f);
    }
    // Auto-start validates the journal entry directly. Only the menu needs the catalog.
    if (boot) games_autostart(g);
    g->roms = calloc(ROM_LIMIT, sizeof *g->roms);
    if (!g->roms) { free(g); return NULL; }
    if (!access(MOUNTED, F_OK)) load_cache(g);
    return g;
}

void games_close(struct games *g)
{
    if (!g) return;
    // The short-lived worker owns its lock and can finish without this UI.
    if (g->scanner) waitpid(g->scanner, NULL, WNOHANG);
    clear_catalog(g, NULL);
    free(g->roms);
    free(g->resume);
    free(g);
}

bool games_scan_pending(const struct games *g)
{
    return g && g->scanner;
}

static unsigned range(const struct games *g, int sys, unsigned *first)
{
    *first = g->start[sys];
    return g->start[sys + 1] - *first;
}

static unsigned visible(const struct games *g, int *out)
{
    unsigned n = 0;
    for (unsigned i = 0; i < g->nroms;) {
        int s = g->roms[i].sys;
        out[n++] = s;
        i = g->start[s + 1];
    }
    return n;
}

static const char *selected(const struct games *g)
{
    if (g->recent_view) return g->index < g->nrecent ? g->roms[g->recent[g->index]].path : NULL;
    unsigned start;
    return g->sys >= 0 && g->index < range(g, g->sys, &start) ?
           g->roms[start + g->index].path : NULL;
}

void games_release_cache(struct games *g)
{
    if (!g) return;
    clear_catalog(g, selected(g));
    free(g->roms);
    g->roms = NULL;
}

// Keep Home on the same console or trailing action when a scan changes
// the list. An empty first boot should still land on the first new game system.
static void reload_home(struct games *g, unsigned *home)
{
    int rows[SYSTEM_COUNT];
    unsigned first = g->nrecent != 0;
    unsigned apps = first + visible(g, rows);
    int sys = *home >= first && *home < apps ? rows[*home - first] : -1;
    load_cache(g);
    unsigned n = visible(g, rows);
    if (*home && *home >= apps) {
        *home = (g->nrecent != 0) + n + (*home != apps);
        return;
    }
    *home = 0;
    for (unsigned i = 0; i < n; ++i)
        if (rows[i] == sys) *home = i + (g->nrecent != 0);
}

bool games_update(struct games *g, unsigned *home)
{
    if (!g) return false;
    bool redraw = false;
    struct stat st;
    if (!stat(GENERATION, &st) && (g->generation.tv_sec != st.st_mtim.tv_sec ||
                                 g->generation.tv_nsec != st.st_mtim.tv_nsec)) {
        g->generation = st.st_mtim;
        g->refresh = true;
    }
    if (g->scanner > 0 && !g->editing) {
        int status;
        pid_t result = waitpid(g->scanner, &status, WNOHANG);
        if (!result || (result < 0 && errno == EINTR)) return false;
        g->scanner = 0;
        if (result > 0 && WIFEXITED(status) && !WEXITSTATUS(status)) {
            // Apps can release the index while a worker finishes. Keep only
            // its on-disk result until Games is displayed again.
            g->notice = NULL;
            if (g->roms && home) reload_home(g, home);
            else if (g->roms) load_cache(g);
            if (g->roms && g->resume && !g->notice) {
                free(g->resume);
                g->resume = NULL;
                g->index = 0;
            }
        } else g->notice = "RESCAN FAILED";
        redraw = true;
    }
    if (g->refresh && !g->editing && !g->scanner && !access(MOUNTED, F_OK) &&
        access(MTP, F_OK) && lock_data()) {
        pid_t child = fork();
        if (!child) {
            // Do not retain the launcher's input or other device descriptors.
            for (int fd = 3; fd < 64; ++fd) close(fd);
            bool ok = atomic_save(CACHE, scan, g);
            // A successful scan acknowledges the completed USB transfer.
            // Both the producer and consumer hold the same lock.
            if (ok && unlink(GENERATION) && errno != ENOENT) ok = false;
            rmdir(USB_LOCK);
            _exit(ok ? 0 : 1);
        }
        g->refresh = false;
        if (child > 0) g->scanner = child;
        else { rmdir(USB_LOCK); g->notice = "RESCAN FAILED"; }
        redraw = true;
    }
    return redraw;
}

static const struct profile inherited = {.aspect = -1};

static bool in_section(const char *line)
{
    size_t n = strlen(line);
    return n >= 3 && *line == '[' && line[n - 1] == ']';
}

static bool section_matches(const char *line, const char *key)
{
    return in_section(line) && strlen(line) == strlen(key) + 2 &&
           !strncasecmp(line + 1, key, strlen(key));
}

static struct profile get_profile(const char *key)
{
    struct profile result = inherited;
    FILE *f = read_file(PROFILES);
    if (!f) {
        result.read_error = errno != ENOENT;
        return result;
    }
    char line[PATH_CAP + 320];
    bool section = false;
    while (fgets(line, sizeof line, f)) {
        char *p = config_trim(line);
        if (in_section(p)) {
            section = section_matches(p, key);
            continue;
        }
        if (!section) continue;
        char *v = strchr(p, '=');
        if (!v) continue;
        *v++ = 0;
        p = config_trim(p);
        v = config_trim(v);
        size_t n = strlen(v);
        if (!strcmp(p, "core") && n < sizeof result.core &&
            strspn(v, "abcdefghijklmnopqrstuvwxyz0123456789_") == n) strcpy(result.core, v);
        if (!strcmp(p, "bios") && (!n || !strcmp(v, "@") || component(v, n))) strcpy(result.bios, v);
        if (!strcmp(p, "aspect")) {
            if (!*v || !strcmp(v, "inherit")) result.aspect = -1;
            else result.aspect = display_mode(v, result.aspect);
        }
    }
    result.read_error = ferror(f);
    if (fclose(f)) result.read_error = true;
    return result;
}

static int core_cpu_mhz(const char *core)
{
    char section[48], line[96];
    snprintf(section, sizeof section, "core:%s", core);
    FILE *f = read_file(PROFILES);
    if (!f) return 0;
    bool match = false;
    int mhz = 0;
    while (fgets(line, sizeof line, f)) {
        char *p = config_trim(line), extra;
        unsigned int value;
        if (in_section(p)) match = section_matches(p, section);
        else if (match && sscanf(p, "cpu_mhz = %u %c", &value, &extra) == 1)
            mhz = flip_cpu_supported(value) ? (int)value : 0;
    }
    fclose(f);
    return mhz;
}

struct save_profile {
    const char *key;
    struct profile value;
    char core_section[48];
    int cpu;
};

static bool emit_profile(FILE *out, const char *key, struct profile p)
{
    if (!p.core[0] && !p.bios[0] && p.aspect < 0) return true;
    return fprintf(out, "\n[%s]\n", key) >= 0 &&
           (!p.core[0] || fprintf(out, "core=%s\n", p.core) >= 0) &&
           (!p.bios[0] || fprintf(out, "bios=%s\n", p.bios) >= 0) &&
           (p.aspect < 0 || fprintf(out, "aspect=%s\n", aspect_keys[p.aspect]) >= 0);
}

static bool write_profile(FILE *out, void *ctx)
{
    const struct save_profile *save = ctx;
    FILE *f = read_file(PROFILES);
    if (!f && errno != ENOENT) return false;
    if (f) {
        char line[PATH_CAP + 320], scanline[sizeof line];
        bool skip = false, ok = true;
        while (fgets(line, sizeof line, f)) {
            strcpy(scanline, line);
            char *p = config_trim(scanline);
            if (in_section(p)) skip = section_matches(p, save->key) ||
                (save->core_section[0] && section_matches(p, save->core_section));
            if (!skip && fputs(line, out) == EOF) { ok = false; break; }
        }
        if (ferror(f)) ok = false;
        fclose(f);
        if (!ok) return false;
    }
    return emit_profile(out, save->key, save->value) &&
           (!save->core_section[0] || !save->cpu ||
            fprintf(out, "\n[%s]\ncpu_mhz=%d\n", save->core_section, save->cpu) >= 0);
}

static bool save_profile(const char *key, struct profile p, const char *core, int cpu)
{
    if (!lock_data()) return false;
    struct save_profile save = {.key = key, .value = p, .cpu = cpu};
    if (core && *core && cpu >= 0)
        snprintf(save.core_section, sizeof save.core_section, "core:%s", core);
    bool ok = (!mkdir(CONFIG, 0755) || errno == EEXIST) &&
              atomic_save(PROFILES, write_profile, &save);
    rmdir(USB_LOCK);
    return ok;
}

static bool display_available(int sys, int mode)
{
    return mode != DISPLAY_MIX || !strcmp(systems[sys].id, "gba");
}

static struct profile effective(const struct games *g, int sys, const char *path,
                                const struct profile *draft, bool system_options)
{
    struct profile base = system_options && draft ? *draft : get_profile(systems[sys].id);
    struct profile game = system_options || !path ? inherited : draft ? *draft : get_profile(path);
    unsigned candidates[72], n = cores_for(g, sys, path, candidates);
    if (!n) return inherited;
    const char *id = g->cores[candidates[0]].id;
    bool base_ok = !base.core[0], game_ok = !game.core[0];
    for (unsigned i = 0; i < n; ++i)
        if (!strcmp(base.core, g->cores[candidates[i]].id)) {
            base_ok = true;
            id = g->cores[candidates[i]].id;
        }
    const char *base_core = id;
    for (unsigned i = 0; i < n; ++i)
        if (!strcmp(game.core, g->cores[candidates[i]].id)) {
            game_ok = true;
            id = g->cores[candidates[i]].id;
        }

    struct profile result = inherited;
    result.read_error = base.read_error || game.read_error;
    strcpy(result.core, id);
    // A BIOS pack follows a valid core choice, not a fallback or override.
    if (game_ok && game.bios[0]) strcpy(result.bios, game.bios);
    else if (base_ok && !strcmp(id, base_core)) strcpy(result.bios, base.bios);
    if (!result.bios[0]) strcpy(result.bios, "@");
    result.aspect = game.aspect >= 0 ? game.aspect :
                    base.aspect >= 0 ? base.aspect : systems[sys].display;
    if (!display_available(sys, result.aspect)) result.aspect = DISPLAY_KEEP;
    return result;
}

static bool contains_firmware(int dir, const char *core)
{
    struct stat st;
    char info[PATH_CAP], line[PATH_CAP];
    snprintf(info, sizeof info, FLIP_LIBRETRO "/%s_libretro.info", core);
    FILE *f = read_file(info);
    if (!f) return true; // No metadata: let the user point RetroArch at a pack.
    bool ok = false, declared = false;
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "firmware", 8)) continue;
        char *p = line + 8;
        p += strspn(p, "0123456789");
        if (strncmp(p, "_path", 5)) continue;
        char *name = strchr(p, '"');
        if (!name) continue;
        char *end = strchr(++name, '"');
        if (!end || !component(name, end - name)) continue;
        declared = true;
        *end = 0;
        if (!fstatat(dir, name, &st, AT_SYMLINK_NOFOLLOW) && S_ISREG(st.st_mode) && st.st_size > 0) {
            ok = true;
            break;
        }
    }
    fclose(f);
    return ok || !declared;
}

static bool pack_valid(const char *core, const char *pack)
{
    int root = open(DATA "/BIOS", DIR_FLAGS);
    if (root < 0) return false;
    int fd = openat(root, pack, DIR_FLAGS);
    close(root);
    if (fd < 0) return false;
    bool ok = contains_firmware(fd, core);
    close(fd);
    return ok;
}

static int pack_sort(const void *a, const void *b) { return strcasecmp(a, b); }

static void find_packs(struct games *g, const char *core)
{
    g->npacks = 0;
    int fd = open(DATA "/BIOS", DIR_FLAGS);
    if (fd < 0) return;
    DIR *dir = fdopendir(fd);
    if (!dir) { close(fd); return; }
    for (struct dirent *e; g->npacks < PACK_LIMIT && (e = readdir(dir));)
        if (component(e->d_name, strlen(e->d_name)) && strcmp(e->d_name, "@")) {
            int sub = openat(fd, e->d_name, DIR_FLAGS);
            if (sub < 0) continue;
            if (contains_firmware(sub, core)) strcpy(g->packs[g->npacks++], e->d_name);
            close(sub);
        }
    closedir(dir);
    qsort(g->packs, g->npacks, sizeof g->packs[0], pack_sort);
}

static const char *const aspects[] = {"Default", "Core aspect", "Fill screen", "Native pixels", "GBA Mix (3:2)", "Soft aspect"};
static int option_sys(const struct games *g, const int *systems_shown, unsigned n)
{
    if (g->recent_view) return g->index < g->nrecent ? g->roms[g->recent[g->index]].sys : -1;
    return g->sys >= 0 ? g->sys : g->index < n ? systems_shown[g->index] : -1;
}

static void add_row(struct file_view *v, const char *s)
{
    snprintf(v->rows[v->count++].name, NAME_SIZE, "%s", s);
}

static const char *catalog_notice(const struct games *g)
{
    if (g->notice) return g->notice;
    return !g->editing && !g->scanner && g->nroms == ROM_LIMIT ? "4096 ROM limit reached" : NULL;
}

void games_show(struct games *g)
{
    if (!g) {
        screen_files(&(struct file_view){.games = true,
                                        .folder = "SYSTEMS", .notice = "NOT ENOUGH MEMORY"});
        return;
    }
    if (!g->roms) {
        g->roms = calloc(ROM_LIMIT, sizeof *g->roms);
        if (g->roms) load_cache(g);
        else g->notice = "NOT ENOUGH MEMORY";
    }
    int rows[SYSTEM_COUNT];
    unsigned n = visible(g, rows), first = 0;
    struct file_view v = {.games = true, .options = g->editing,
                          .charge = g->charge, .charging = g->charging,
                          .notice = g->scanner && !g->notice ? "SCANNING DATA/ROMS..." : catalog_notice(g)};
    if (g->editing) {
        int sys = option_sys(g, rows, n);
        if (sys < 0) return;
        struct profile p = effective(g, sys, selected(g), &g->draft, g->system_options);
        int i = core_index(g, p.core);
        v.folder = g->system_options ? systems[sys].title : selected(g);
        if (!g->system_options && v.folder) {
            const char *base = strrchr(v.folder, '/');
            v.folder = base ? base + 1 : v.folder;
        }
        v.selected = g->option;
        char value[NAME_SIZE];
        snprintf(value, sizeof value, "Core: %s%s", g->draft.core[0] ? "" : "* ",
                 i >= 0 ? g->cores[i].title : "UNAVAILABLE");
        add_row(&v, value);
        snprintf(value, sizeof value, "BIOS: %s%.220s", g->draft.bios[0] ? "" : "* ",
                 !strcmp(p.bios, "@") ? "DATA/BIOS" : p.bios);
        add_row(&v, value);
        snprintf(value, sizeof value, "Display: %s%s", g->draft.aspect < 0 ? "* " : "",
                 aspects[p.aspect < 0 ? 0 : p.aspect]);
        add_row(&v, value);
        int mhz = g->draft_cpu < 0 ? core_cpu_mhz(p.core) : g->draft_cpu;
        if (access(FLIP_CPU_CLOCK_RATE, R_OK))
            snprintf(value, sizeof value, "CPU: Unavailable");
        else if (mhz)
            snprintf(value, sizeof value, "CPU: %d MHz (core)", mhz);
        else
            snprintf(value, sizeof value, "CPU: System (core)");
        add_row(&v, value);
        add_row(&v, "Save options");
        add_row(&v, "Reset to defaults");
    } else {
        if (g->recent_view) n = g->nrecent;
        else if (g->sys >= 0) n = range(g, g->sys, &first);
        if (g->index >= n) g->index = n ? n - 1 : 0;
        unsigned start = list_first(g->list_first_row, g->index, n, FILE_ROWS);
        g->list_first_row = start;
        v.folder = g->recent_view ? "Recently Played" : g->sys < 0 ? "Consoles" : systems[g->sys].title;
        v.selected = g->index - start;
        v.previous = start != 0;
        v.more = start + FILE_ROWS < n;
        for (unsigned i = start; i < n && v.count < FILE_ROWS; ++i) {
            if (!g->recent_view && g->sys < 0) { add_row(&v, systems[rows[i]].title); continue; }
            const struct rom *rom = &g->roms[g->recent_view ? g->recent[i] : first + i];
            const char *name = rom->path + rom->name;
            const char *dot = strrchr(name, '.');
            if (dot && dot > name) {
                char title[NAME_SIZE];
                snprintf(title, sizeof title, "%.*s", (int)(dot - name), name);
                add_row(&v, title);
            } else add_row(&v, name);
        }
    }
    screen_files(&v);
}

static unsigned cycle(unsigned at, int step, unsigned n)
{
    return (at + n + step) % n;
}

static bool edit_key(struct games *g, int key, int sys)
{
    const char *path = selected(g);
    if (key == KEY_LEFTCTRL) { g->editing = false; return !g->system_options; }
    if (key == KEY_UP) g->option = cycle(g->option, -1, 6);
    if (key == KEY_DOWN) g->option = cycle(g->option, 1, 6);
    int step = key == KEY_LEFT ? -1 : key == KEY_RIGHT || key == KEY_LEFTALT ? 1 : 0;
    if (step && g->option == 0) {
        unsigned n = cores_for(g, sys, path, g->choices), at = 0;
        for (unsigned i = 0; i < n; ++i)
            if (!strcmp(g->cores[g->choices[i]].id, g->draft.core)) at = i + 1;
        at = cycle(at, step, n + 1);
        strcpy(g->draft.core, at ? g->cores[g->choices[at - 1]].id : "");
        g->draft.bios[0] = 0;
        g->draft_cpu = -1;
    }
    if (step && g->option == 1) {
        struct profile p = effective(g, sys, path, &g->draft, g->system_options);
        find_packs(g, p.core);
        unsigned at = !strcmp(g->draft.bios, "@") ? 1 : 0;
        for (unsigned i = 0; i < g->npacks; ++i)
            if (!strcmp(g->draft.bios, g->packs[i])) at = i + 2;
        at = cycle(at, step, g->npacks + 2);
        strcpy(g->draft.bios, at > 1 ? g->packs[at - 2] : at == 1 ? "@" : "");
        if (!g->npacks) g->notice = "NO COMPATIBLE BIOS PACKS";
    }
    if (step && g->option == 2) {
        do {
            g->draft.aspect = (int)cycle(g->draft.aspect + 1, step, DISPLAY_SOFT + 2) - 1;
        } while (!display_available(sys, g->draft.aspect));
    }
    if (step && g->option == 3) {
        struct profile p = effective(g, sys, path, &g->draft, g->system_options);
        if (!access(FLIP_CPU_CLOCK_RATE, R_OK) && p.core[0]) {
            int mhz = g->draft_cpu < 0 ? core_cpu_mhz(p.core) : g->draft_cpu;
            unsigned n = sizeof flip_cpu_mhz / sizeof *flip_cpu_mhz, at = 0;
            for (unsigned i = 0; i < n; ++i)
                if ((int)flip_cpu_mhz[i] == mhz) at = i + 1;
            at = cycle(at, step, n + 1);
            g->draft_cpu = at ? (int)flip_cpu_mhz[at - 1] : 0;
            g->notice = "APPLIES TO ALL GAMES USING THIS CORE";
        } else g->notice = "CPU CONTROL UNAVAILABLE";
    }
    if (key == KEY_ENTER || (key == KEY_LEFTALT && g->option >= 4)) {
        if (key == KEY_LEFTALT && g->option == 5) {
            g->draft = inherited;
            g->draft_cpu = -1; // Reset the ROM/system, never a shared core preference.
        }
        struct profile p = effective(g, sys, path, &g->draft, g->system_options);
        if (save_profile(path ? path : systems[sys].id, g->draft, p.core, g->draft_cpu)) {
            g->editing = false;
            g->notice = "OPTIONS SAVED";
        } else g->notice = "CANNOT SAVE; TURN USB OFF";
    }
    return g->editing || !g->system_options;
}

void games_resume(struct games *g, const char *path, const char *status)
{
    if (!g) return;
    g->recent_view = getenv("FLIP_RECENT_VIEW") != NULL;
    if (relative(path)) g->resume = strdup(path);
    g->refresh = !g->nroms && access(CACHE, F_OK) != 0;
    // A resumed launcher must still notice an unacknowledged transfer.
    restore(g);
    if (strcmp(status, "0")) {
        snprintf(g->detail, sizeof g->detail, "%.120s", status);
        g->notice = g->detail;
    }
}

#ifndef FLIP_EXEC_GAME
#define FLIP_EXEC_GAME execv
#endif

static bool launch(struct games *g, int sys, const char *path, bool boot)
{
    if (!access(MTP, F_OK) || g->scanner) {
        g->notice = "WAIT FOR SCAN OR TURN USB OFF";
        return true;
    }
    struct profile p = effective(g, sys, path, NULL, false);
    // A transient read failure must not auto-start a different core and save slot.
    if (boot && p.read_error) { g->notice = "CANNOT READ GAMES.INI"; return true; }
    if (!p.core[0]) { g->notice = "NO COMPATIBLE CORE"; return true; }
    if (strcmp(p.bios, "@") && !pack_valid(p.core, p.bios)) {
        g->notice = "BIOS PACK MISSING OR INCOMPATIBLE";
        return true;
    }
    char aspect[] = {(char)('0' + p.aspect), 0};
    char clock[12];
    snprintf(clock, sizeof clock, "%d",
             access(FLIP_CPU_CLOCK_RATE, R_OK) ? 0 : core_cpu_mhz(p.core));
    char *args[] = {FLIP_BIN "/flip-helper", "--game", (char *)path, p.core, p.bios,
                    aspect, clock, boot ? "--boot" : NULL, NULL};
    if (g->recent_view) setenv("FLIP_RECENT_VIEW", "1", 1);
    else unsetenv("FLIP_RECENT_VIEW");
    if (!boot) screen_status("GAMES", "STARTING GAME...");
    screen_close();
    FLIP_EXEC_GAME(args[0], args);
    if (!screen_open()) return false;
    g->notice = "CANNOT START FLIP HELPER";
    return true;
}

static void games_autostart(struct games *g)
{
    if (!autostart_enabled()) return;
    if (!lock_data()) {
        boot_failure("DATA", "busy or unavailable");
        return;
    }
    // The visible list filters missing games. Never silently boot its runner-up.
    FILE *f = read_file(RECENT);
    char path[PATH_CAP];
    bool valid = f && fgets(path, sizeof path, f) && !ferror(f) && strchr(path, '\n');
    if (f && fclose(f)) valid = false;
    int sys = -1;
    if (valid) {
        path[strcspn(path, "\n")] = 0;
        if (relative(path)) sys = identify(g, path);
    }
    if (sys < 0) {
        boot_failure("history", "missing, invalid or unsupported entry");
    } else {
        char full[sizeof DATA + 6 + PATH_CAP];
        snprintf(full, sizeof full, DATA "/ROMs/%s", path);
        FILE *rom = read_file(full);
        if (!rom) {
            boot_failure("ROM", strerror(errno));
            sys = -1;
        } else {
            if (fgetc(rom) == EOF || ferror(rom)) sys = -1;
            if (fclose(rom)) sys = -1;
            if (sys < 0) boot_failure("ROM", "empty or unreadable");
        }
    }
    rmdir(USB_LOCK);
    if (sys >= 0) {
        launch(g, sys, path, true);
        boot_failure("launch", g->notice ? g->notice : "display unavailable");
    }
}

bool games_key(struct games *g, int key)
{
    if (!g) return key != KEY_LEFTCTRL;
    g->notice = NULL;
    int rows[SYSTEM_COUNT];
    unsigned consoles = visible(g, rows), n = consoles, first;
    int sys = option_sys(g, rows, n);
    if (g->editing) return sys < 0 || edit_key(g, key, sys);
    if (key == KEY_SPACE) { g->refresh = true; return true; }
    if (key == KEY_LEFTCTRL) {
        if (g->recent_view) { g->recent_view = false; g->sys = -1; return false; }
        if (g->sys < 0) return false;
        g->index = 0;
        while (g->index < n && rows[g->index] != g->sys) ++g->index;
        g->sys = -1;
        return false;
    }
    if (g->recent_view) n = g->nrecent;
    else if (g->sys >= 0) n = range(g, g->sys, &first);
    if (key == KEY_UP && g->index) --g->index;
    if (key == KEY_DOWN && g->index + 1 < n) ++g->index;
    if (key == KEY_LEFT) g->index = g->index > FILE_ROWS ? g->index - FILE_ROWS : 0;
    if (key == KEY_RIGHT && n) g->index = g->index + FILE_ROWS < n ? g->index + FILE_ROWS : n - 1;
    sys = option_sys(g, rows, consoles);
    if (sys < 0) return true;
    const char *path = selected(g);
    if (key == KEY_LEFTSHIFT) {
        if (!access(MTP, F_OK) || g->scanner) {
            g->notice = "WAIT FOR SCAN OR TURN USB OFF";
        } else {
            g->draft = get_profile(path ? path : systems[sys].id);
            g->system_options = !path;
            g->option = 0;
            g->draft_cpu = -1;
            g->editing = true;
        }
    }
    if (key == KEY_LEFTALT) {
        if (!g->recent_view && g->sys < 0) { g->sys = sys; g->index = 0; return true; }
        if (!path) return true;
        return launch(g, sys, path, false);
    }
    return true;
}

static unsigned home_titles(struct games *g, const char **titles)
{
    unsigned count = 0;
    if (g && !access(MOUNTED, F_OK)) {
        if (!g->roms) {
            g->roms = calloc(ROM_LIMIT, sizeof *g->roms);
            if (g->roms) load_cache(g);
        }
        if (g->nrecent) {
            if (titles) titles[count] = "Recently Played";
            ++count;
        }
        int rows[SYSTEM_COUNT];
        unsigned n = visible(g, rows);
        if (titles)
            for (unsigned i = 0; i < n; ++i) titles[count + i] = systems[rows[i]].title;
        count += n;
    }
    if (titles) {
        titles[count] = "Apps";
        titles[count + 1] = "Settings";
    }
    return count + 2;
}

unsigned games_home_count(struct games *g)
{
    return home_titles(g, NULL);
}

const char *games_home_title(struct games *g, unsigned index)
{
    const char *titles[SYSTEM_COUNT + 3];
    unsigned count = home_titles(g, titles);
    return titles[index < count ? index : count - 1];
}

static bool home_console(const struct games *g, unsigned index, unsigned count)
{
    return g && index < count - 2 && (index || !g->nrecent);
}

bool games_home_options(struct games *g, unsigned index)
{
    if (!home_console(g, index, games_home_count(g))) return false;
    // The existing system editor indexes consoles only, without Recently Played.
    g->recent_view = false;
    g->sys = -1;
    g->index = index - (g->nrecent != 0);
    games_key(g, KEY_LEFTSHIFT);
    return g->editing;
}

void games_home_show(struct games *g, unsigned index, int charge, bool charging, bool refused)
{
    const char *titles[SYSTEM_COUNT + 3];
    unsigned count = home_titles(g, titles);
    if (index >= count) index = count - 1;
    unsigned start = g ? list_first(g->home_first, index, count, FILE_ROWS) : 0;
    if (g) g->home_first = start;
    struct file_view v = {.games = true, .home = true,
        .selected = index - start, .charge = charge, .charging = charging,
        .console = home_console(g, index, count),
        .notice = refused ? "DATA unavailable" : g ? catalog_notice(g) : NULL};
    if (g) g->notice = NULL;
    for (unsigned i = start; i < count && v.count < FILE_ROWS; ++i)
        add_row(&v, titles[i]);
    screen_files(&v);
}

bool games_home_enter(struct games *g, unsigned index)
{
    unsigned count = games_home_count(g);
    if (!g || index >= count - 2) return false;
    int rows[SYSTEM_COUNT];
    visible(g, rows);
    g->recent_view = g->nrecent && !index;
    g->sys = g->recent_view ? -1 : rows[index - (g->nrecent != 0)];
    g->index = 0;
    g->editing = false;
    g->notice = NULL;
    return true;
}

unsigned games_home_focus(struct games *g)
{
    if (!g) return 0;
    if (g->recent_view) return 0;
    if (g->sys < 0) return g->index + (g->nrecent != 0);
    int rows[SYSTEM_COUNT];
    unsigned n = visible(g, rows), i = 0;
    while (i < n && rows[i] != g->sys) ++i;
    return i < n ? i + (g->nrecent != 0) : 0;
}

void games_battery(struct games *g, int charge, bool charging)
{
    if (!g) return;
    g->charge = charge;
    g->charging = charging;
}
