#define _POSIX_C_SOURCE 200809L
#include "games.h"
#include "explorer.h"
#include "keypad.h"
#include "screen.h"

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

#define DATA FLIP_RUN "/flip-data"
#define MOUNTED DATA ".mounted"
#define USB_LOCK FLIP_RUN "/flip-usb.lock"
#define MTP FLIP_RUN "/flip-usb.ffs"
#define GENERATION FLIP_RUN "/flip-games.rescan"
#define CACHE DATA "/.flip-games-v1"
#define PROFILES DATA "/.flip-game-profiles-v1"
#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)
enum { PATH_CAP = 768, ROM_LIMIT = 4096, PACK_LIMIT = 24, DEPTH = 12 };

static const struct system {
    const char *id, *title, *cores;
} systems[] = {
    {"gb", "Game Boy", "gearboy|gambatte|mgba"},
    {"gbc", "Game Boy Color", "gearboy|gambatte|mgba"},
    {"gba", "GBA", "gpsp|mgba"},
    {"nes", "NES / Famicom", "fceumm|quicknes"},
    {"snes", "SNES", "snes9x2005|snes9x2002"},
    {"megadrive", "Mega Drive", "genesisplusgx|picodrive|genesisplusgxwide"},
    {"segacd", "Sega CD", "genesisplusgx|picodrive|genesisplusgxwide"},
    {"sega32x", "Sega 32X", "picodrive"},
    {"sms", "Master System", "gearsystem|genesisplusgx|smsplus|picodrive|genesisplusgxwide"},
    {"gg", "Game Gear", "gearsystem|genesisplusgx|smsplus|picodrive|genesisplusgxwide"},
    {"sg1000", "SG-1000", "gearsystem|genesisplusgx|smsplus|picodrive|genesisplusgxwide"},
    {"ps1", "PlayStation", "pcsx_rearmed"},
    {"pce", "PC Engine", "mednafen_pce_fast"},
    {"arcade", "Arcade", "mame2003_plus|mame2003|mame2000"},
    {"ngp", "Neo Geo Pocket", "race"}, {"ws", "WonderSwan", "mednafen_wswan"},
    {"atari2600", "Atari 2600", "stella2014"}, {"atari5200", "Atari 5200", "a5200|atari800"},
    {"atari7800", "Atari 7800", "prosystem"}, {"atari8bit", "Atari 8-bit", "atari800"},
    {"lynx", "Atari Lynx", "handy"}, {"coleco", "ColecoVision", "gearcoleco"},
    {"msx", "MSX", "bluemsx|fmsx"}, {"cpc", "Amstrad CPC", "cap32"},
    {"zxspectrum", "ZX Spectrum", "fuse"}, {"zx81", "ZX81", "81"},
    {"intellivision", "Intellivision", "freeintv"}, {"odyssey2", "Odyssey 2", "o2em"},
    {"vectrex", "Vectrex", "vecx"}, {"channelf", "Channel F", "freechaf"},
    {"supervision", "Supervision", "potator"}, {"arduboy", "Arduboy", "arduous"},
    {"pokemini", "Pokemon Mini", "pokemini"}, {"gameandwatch", "Game & Watch", "gw"},
    {"pico8", "PICO-8", "retro8"}, {"chip8", "CHIP-8", "jaxe"}, {"tic80", "TIC-80", "tic80"},
    {"bk", "Elektronika BK", "bk"}, {"thomson", "Thomson", "theodore"},
    {"pc88", "PC-88", "quasi88"}, {"x1", "Sharp X1", "x1"},
    {"mac", "Macintosh", "minivmac"}, {"vmu", "Dreamcast VMU", "vemulator"},
    {"ti", "TI Calculator", "numero"}, {"doom", "Doom", "prboom"},
    {"quake", "Quake", "tyrquake"}, {"wolfenstein", "Wolfenstein", "ecwolf"},
    {"scummvm", "ScummVM", "scummvm"}, {"cavestory", "Cave Story", "nxengine"},
    {"cannonball", "Cannonball", "cannonball"}, {"dinothawr", "Dinothawr", "dinothawr"},
    {"flashback", "Flashback", "reminiscence"}, {"jumpnbump", "Jump 'n Bump", "jumpnbump"},
    {"lutro", "Lutro", "lutro"}, {"chailove", "ChaiLove", "chailove"},
    {"lowresnx", "LowRes NX", "lowresnx"}, {"microw8", "MicroW8", "uw8"},
    {"wasm4", "WASM-4", "wasm4"}, {"vaporspec", "VaporSpec", "vaporspec"},
    {"xrick", "XRick", "xrick"}, {"cdg", "PocketCDG", "pocketcdg"}, {"gme", "Game Music", "gme"},
};
enum { SYSTEM_COUNT = sizeof systems / sizeof *systems };
struct core { char id[32], title[64], formats[192]; };
struct rom { char *path; int sys; };
struct profile { char core[32], bios[NAME_SIZE]; int aspect; }; // -1: inherit
struct games {
    struct core cores[72];
    unsigned ncores;
    struct rom *roms;
    unsigned nroms, index, option, choices[72], npacks;
    int sys; // -1: system list
    bool editing, system_options;
    pid_t scanner;
    struct timespec generation;
    bool refresh;
    char *resume;
    struct profile draft;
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
    // Distinct cartridge formats win over folder names. In particular a GBA
    // core that also accepts GB must not cause a second listing for one ROM.
    const char *preferred =
        token("gb|dmg", suffix) ? "gb" : token("gbc|cgb", suffix) ? "gbc" :
        token("gba|agb|gbz|u1", suffix) ? "gba" : token("nes|fds|unf|unif", suffix) ? "nes" :
        token("sfc|smc|fig|bsx|swc", suffix) ? "snes" :
        token("md|smd|gen|mdx", suffix) ? "megadrive" : token("32x|pco", suffix) ? "sega32x" :
        token("sms", suffix) ? "sms" : token("gg", suffix) ? "gg" : token("sg", suffix) ? "sg1000" :
        token("ngp|ngc|ngpc|npc", suffix) ? "ngp" : token("ws|wsc", suffix) ? "ws" :
        token("pce", suffix) ? "pce" : NULL;
    if (preferred)
        for (int s = 0; s < SYSTEM_COUNT; ++s)
            if (!strcmp(preferred, systems[s].id))
                return cores_for(g, s, path, NULL) ? s : -1;
    // Explicit system folders disambiguate .bin, .zip and disc images.
    const char *slash = strchr(path, '/');
    if (slash) {
        char top[NAME_SIZE];
        snprintf(top, sizeof top, "%.*s", (int)(slash - path), path);
        for (int s = 0; s < SYSTEM_COUNT; ++s)
            if (!strcasecmp(top, systems[s].id))
                return cores_for(g, s, path, NULL) ? s : -1;
    }
    if (token("bin|rom|zip|cue|chd|iso|img|m3u|dsk|exe|png|game|sgb", suffix)) return -1;
    int match = -1;
    for (int s = 0; s < SYSTEM_COUNT; ++s) {
        if (!strcmp(systems[s].id, "xrick") || !cores_for(g, s, path, NULL)) continue;
        if (match >= 0) return -1;
        match = s;
    }
    return match;
}

static FILE *read_file(const char *path)
{
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return NULL;
    struct stat st;
    FILE *f = !fstat(fd, &st) && S_ISREG(st.st_mode) ? fdopen(fd, "r") : NULL;
    if (!f) close(fd);
    return f;
}

static bool atomic_save(const char *path, bool (*write)(FILE *, void *), void *ctx)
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

static bool lock_data(void)
{
    if (mkdir(USB_LOCK, 0700)) return false;
    if (!access(MOUNTED, F_OK) && access(MTP, F_OK)) return true;
    rmdir(USB_LOCK);
    return false;
}

static bool walk(const struct games *g, int fd, char path[PATH_CAP], size_t off,
                 unsigned depth, unsigned *count, FILE *out)
{
    DIR *dir = fdopendir(fd);
    if (!dir) { close(fd); return false; }
    bool ok = true;
    while (*count < ROM_LIMIT) {
        errno = 0;
        struct dirent *e = readdir(dir);
        if (!e) { ok = !errno; break; }
        size_t n = strlen(e->d_name);
        if (!component(e->d_name, n) || off + n + 2 >= PATH_CAP) continue;
        memcpy(path + off, e->d_name, n + 1);
        struct stat st;
        if (fstatat(fd, e->d_name, &st, AT_SYMLINK_NOFOLLOW)) continue;
        if (S_ISDIR(st.st_mode) && depth < DEPTH) {
            int sub = openat(fd, e->d_name, DIR_FLAGS);
            if (sub < 0) { ok = false; break; }
            path[off + n] = '/';
            if (!walk(g, sub, path, off + n + 1, depth + 1, count, out)) {
                ok = false;
                break;
            }
        } else if (S_ISREG(st.st_mode) && st.st_size > 0) {
            int s = identify(g, path);
            if (s >= 0) {
                if (fprintf(out, "%s\t%s\n", systems[s].id, path) < 0) { ok = false; break; }
                ++*count;
            }
        }
    }
    closedir(dir);
    return ok;
}

static bool scan(FILE *out, void *ctx)
{
    int fd = open(DATA "/ROMs", DIR_FLAGS);
    if (fd < 0) return errno == ENOENT;
    unsigned count = 0;
    char path[PATH_CAP];
    return walk(ctx, fd, path, 0, 0, &count, out);
}

static int compare_rom(const void *p, const void *q)
{
    const struct rom *a = p, *b = q;
    if (a->sys != b->sys) return a->sys - b->sys;
    const char *x = strrchr(a->path, '/'), *y = strrchr(b->path, '/');
    int cmp = strcasecmp(x ? x + 1 : a->path, y ? y + 1 : b->path);
    return cmp ? cmp : strcmp(a->path, b->path);
}

static void restore(struct games *g)
{
    if (!g->resume) return;
    for (unsigned i = 0; i < g->nroms; ++i)
        if (!strcmp(g->resume, g->roms[i].path)) {
            g->sys = g->roms[i].sys;
            g->index = 0;
            while (i && g->roms[i - 1].sys == g->sys) { --i; ++g->index; }
            free(g->resume);
            g->resume = NULL;
            return;
        }
}

static void load_cache(struct games *g)
{
    FILE *f = read_file(CACHE);
    if (!f) return;
    for (unsigned i = 0; i < g->nroms; ++i) free(g->roms[i].path);
    g->nroms = 0;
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
        while (s < SYSTEM_COUNT && strcmp(line, systems[s].id)) ++s;
        if (s == SYSTEM_COUNT || !cores_for(g, s, path, NULL)) continue;
        char *copy = strdup(path);
        if (!copy) break;
        g->roms[g->nroms++] = (struct rom){copy, s};
    }
    fclose(f);
    qsort(g->roms, g->nroms, sizeof *g->roms, compare_rom);
    restore(g);
}

struct games *games_open(void)
{
    struct games *g = calloc(1, sizeof *g);
    if (!g) return NULL;
    g->roms = calloc(ROM_LIMIT, sizeof *g->roms);
    if (!g->roms) { free(g); return NULL; }
    g->sys = -1;
    g->refresh = true;
    FILE *f = read_file(FLIP_LIBRETRO "/systems");
    if (f) {
        while (g->ncores < sizeof g->cores / sizeof *g->cores) {
            struct core *c = &g->cores[g->ncores];
            if (fscanf(f, "%31[a-z0-9_]\t%63[^\t\n]\t%191s ", c->id, c->title, c->formats) != 3)
                break;
            ++g->ncores;
        }
        fclose(f);
    }
    if (!access(MOUNTED, F_OK)) load_cache(g);
    return g;
}

void games_close(struct games *g)
{
    if (!g) return;
    // The short-lived worker owns its lock and can finish without this UI.
    if (g->scanner) waitpid(g->scanner, NULL, WNOHANG);
    for (unsigned i = 0; i < g->nroms; ++i) free(g->roms[i].path);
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
    unsigned i = 0;
    while (i < g->nroms && g->roms[i].sys < sys) ++i;
    *first = i;
    while (i < g->nroms && g->roms[i].sys == sys) ++i;
    return i - *first;
}

static unsigned visible(const struct games *g, int *out)
{
    unsigned n = 0;
    int prev = -1;
    for (unsigned i = 0; i < g->nroms; ++i) {
        int s = g->roms[i].sys;
        if (s != prev) out[n++] = s;
        prev = s;
    }
    return n;
}

static const char *selected(const struct games *g)
{
    unsigned start;
    return g->sys >= 0 && g->index < range(g, g->sys, &start) ?
           g->roms[start + g->index].path : NULL;
}

bool games_update(struct games *g)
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
            const char *path = selected(g);
            if (path && !g->resume) g->resume = strdup(path);
            load_cache(g);
            if (g->resume) {
                free(g->resume);
                g->resume = NULL;
                g->index = 0;
            }
            g->notice = NULL;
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

static bool parse_profile(const char *line, struct profile *out)
{
    char core[32], bios[NAME_SIZE], extra;
    int a;
    if (sscanf(line, "%31[a-z0-9_-]\t%255[^\t\n]\t%d %c", core, bios, &a, &extra) != 3 ||
        (strcmp(bios, "-") && strcmp(bios, "@") && !component(bios, strlen(bios))) ||
        a < -1 || a > 2) return false;
    *out = (struct profile){.aspect = a};
    if (strcmp(core, "-")) strcpy(out->core, core);
    if (strcmp(bios, "-")) strcpy(out->bios, bios);
    return true;
}

static struct profile get_profile(const char *key)
{
    FILE *f = read_file(PROFILES);
    struct profile result = inherited;
    if (!f) return result;
    char line[PATH_CAP + 320];
    while (fgets(line, sizeof line, f)) {
        char *value = strchr(line, '\t');
        if (value && (size_t)(value - line) == strlen(key) && !memcmp(line, key, strlen(key)) &&
            parse_profile(value + 1, &result)) break;
    }
    fclose(f);
    return result;
}

struct save_profile { const char *key; struct profile value; };
static bool write_profile(FILE *out, void *ctx)
{
    const struct save_profile *save = ctx;
    FILE *f = read_file(PROFILES);
    if (!f && errno != ENOENT) return false;
    if (f) {
        char line[PATH_CAP + 320];
        while (fgets(line, sizeof line, f)) {
            const char *sep = strchr(line, '\t');
            if (sep && (size_t)(sep - line) == strlen(save->key) &&
                !memcmp(line, save->key, strlen(save->key))) continue;
            if (fputs(line, out) == EOF) { fclose(f); return false; }
        }
        bool ok = !ferror(f);
        fclose(f);
        if (!ok) return false;
    }
    const struct profile *p = &save->value;
    if (!p->core[0] && !p->bios[0] && p->aspect < 0) return true;
    return fprintf(out, "%s\t%s\t%s\t%d\n", save->key, p->core[0] ? p->core : "-",
                   p->bios[0] ? p->bios : "-", p->aspect) > 0;
}

static bool save_profile(const char *key, struct profile p)
{
    if (!lock_data()) return false;
    struct save_profile save = {key, p};
    bool ok = atomic_save(PROFILES, write_profile, &save);
    rmdir(USB_LOCK);
    return ok;
}

static struct profile effective(const struct games *g, int sys, const char *path,
                                const struct profile *draft, bool system_options)
{
    struct profile base = system_options && draft ? *draft : get_profile(systems[sys].id);
    struct profile game = system_options || !path ? inherited : draft ? *draft : get_profile(path);
    unsigned candidates[72], n = cores_for(g, sys, path, candidates);
    if (!n) return inherited;
    const char *id = g->cores[candidates[0]].id;
    for (unsigned i = 0; i < n; ++i)
        if (!strcmp(base.core, g->cores[candidates[i]].id)) id = g->cores[candidates[i]].id;
    const char *base_core = id;
    for (unsigned i = 0; i < n; ++i)
        if (!strcmp(game.core, g->cores[candidates[i]].id)) id = g->cores[candidates[i]].id;

    struct profile result = inherited;
    strcpy(result.core, id);
    // A BIOS pack follows its core, not a later override to a different core.
    if (game.bios[0]) strcpy(result.bios, game.bios);
    else if (!strcmp(id, base_core)) strcpy(result.bios, base.bios);
    if (!result.bios[0]) strcpy(result.bios, "@");
    result.aspect = game.aspect >= 0 ? game.aspect : base.aspect >= 0 ? base.aspect : 0;
    return result;
}

static bool contains_firmware(int dir, const char *core)
{
    struct stat st;
    if (!strcmp(core, "gearboy")) {
        return (!fstatat(dir, "dmg_boot.bin", &st, AT_SYMLINK_NOFOLLOW) &&
                S_ISREG(st.st_mode) && st.st_size == 256) ||
               (!fstatat(dir, "cgb_boot.bin", &st, AT_SYMLINK_NOFOLLOW) &&
                S_ISREG(st.st_mode) && st.st_size == 2304);
    }
    char info[PATH_CAP], line[PATH_CAP];
    snprintf(info, sizeof info, FLIP_LIBRETRO "/%s_libretro.info", core);
    FILE *f = read_file(info);
    if (!f) return false;
    bool ok = false;
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "firmware", 8)) continue;
        char *p = line + 8;
        p += strspn(p, "0123456789");
        if (strncmp(p, "_path", 5)) continue;
        char *name = strchr(p, '"');
        if (!name) continue;
        char *end = strchr(++name, '"');
        if (!end || !component(name, end - name)) continue;
        *end = 0;
        if (!fstatat(dir, name, &st, AT_SYMLINK_NOFOLLOW) && S_ISREG(st.st_mode) && st.st_size > 0) {
            ok = true;
            break;
        }
    }
    fclose(f);
    return ok;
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

static const char *const aspects[] = {"RETROARCH DEFAULT", "CORE ASPECT", "FILL SCREEN"};
static int option_sys(const struct games *g, const int *systems_shown, unsigned n)
{
    return g->sys >= 0 ? g->sys : g->index < n ? systems_shown[g->index] : -1;
}

static void add_row(struct file_view *v, const char *s)
{
    snprintf(v->rows[v->count++].name, NAME_SIZE, "%s", s);
}

void games_show(struct games *g)
{
    if (!g) {
        screen_files(&(struct file_view){.games = true, .systems = true,
                                        .folder = "SYSTEMS", .notice = "NOT ENOUGH MEMORY"});
        return;
    }
    int rows[SYSTEM_COUNT];
    unsigned n = visible(g, rows), first = 0;
    struct file_view v = {.games = true, .systems = true,
                          .notice = g->notice ? g->notice : g->scanner ? "SCANNING DATA/ROMS..." : NULL};
    if (g->editing) {
        int sys = option_sys(g, rows, n);
        if (sys < 0) return;
        struct profile p = effective(g, sys, selected(g), &g->draft, g->system_options);
        int i = core_index(g, p.core);
        v.folder = g->system_options ? "SYSTEM OPTIONS" : "GAME OPTIONS";
        v.help = "LEFT/RIGHT CHANGE   START SAVE   B CANCEL";
        v.selected = g->option;
        char value[NAME_SIZE];
        snprintf(value, sizeof value, "CORE: %s%s", g->draft.core[0] ? "" : "* ",
                 i >= 0 ? g->cores[i].title : "UNAVAILABLE");
        add_row(&v, value);
        snprintf(value, sizeof value, "BIOS: %s%.220s", g->draft.bios[0] ? "" : "* ",
                 !strcmp(p.bios, "@") ? "DATA/BIOS" : p.bios);
        add_row(&v, value);
        snprintf(value, sizeof value, "DISPLAY: %s%s", g->draft.aspect < 0 ? "* " : "",
                 aspects[p.aspect < 0 ? 0 : p.aspect]);
        add_row(&v, value);
        add_row(&v, "SAVE OPTIONS");
        add_row(&v, "RESET TO DEFAULTS");
    } else {
        if (g->sys >= 0) n = range(g, g->sys, &first);
        if (g->index >= n) g->index = n ? n - 1 : 0;
        unsigned start = g->index / FILE_ROWS * FILE_ROWS;
        v.folder = g->sys < 0 ? "SYSTEMS" : systems[g->sys].title;
        v.help = g->sys < 0 ? "X SYSTEM OPTIONS    Y RESCAN" : "X GAME OPTIONS    Y RESCAN";
        v.selected = g->index - start;
        v.previous = start != 0;
        v.more = start + FILE_ROWS < n;
        for (unsigned i = start; i < n && v.count < FILE_ROWS; ++i) {
            if (g->sys < 0) { add_row(&v, systems[rows[i]].title); continue; }
            const char *path = g->roms[first + i].path;
            const char *name = strrchr(path, '/');
            name = name ? name + 1 : path;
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
    if (key == KEY_LEFTCTRL) { g->editing = false; return true; }
    if (key == KEY_UP) g->option = cycle(g->option, -1, 5);
    if (key == KEY_DOWN) g->option = cycle(g->option, 1, 5);
    int step = key == KEY_LEFT ? -1 : key == KEY_RIGHT || key == KEY_LEFTALT ? 1 : 0;
    if (step && g->option == 0) {
        unsigned n = cores_for(g, sys, path, g->choices), at = 0;
        for (unsigned i = 0; i < n; ++i)
            if (!strcmp(g->cores[g->choices[i]].id, g->draft.core)) at = i + 1;
        at = cycle(at, step, n + 1);
        strcpy(g->draft.core, at ? g->cores[g->choices[at - 1]].id : "");
        g->draft.bios[0] = 0;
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
    if (step && g->option == 2)
        g->draft.aspect = (int)cycle(g->draft.aspect + 1, step, 4) - 1;
    if (key == KEY_ENTER || (key == KEY_LEFTALT && g->option >= 3)) {
        if (key == KEY_LEFTALT && g->option == 4) g->draft = inherited;
        if (save_profile(path ? path : systems[sys].id, g->draft)) {
            g->editing = false;
            g->notice = "OPTIONS SAVED";
        } else g->notice = "CANNOT SAVE; TURN USB OFF";
    }
    return true;
}

void games_resume(struct games *g, const char *path, const char *status)
{
    if (!g) return;
    if (relative(path)) g->resume = strdup(path);
    g->refresh = !g->nroms && access(CACHE, F_OK) != 0;
    struct stat st;
    if (!stat(GENERATION, &st)) g->generation = st.st_mtim;
    restore(g);
    if (strcmp(status, "0")) {
        snprintf(g->detail, sizeof g->detail, "%.120s", status);
        g->notice = g->detail;
    }
}

#ifndef FLIP_EXEC_GAME
#define FLIP_EXEC_GAME execv
#endif

bool games_key(struct games *g, int key)
{
    if (!g) return key != KEY_LEFTCTRL;
    g->notice = NULL;
    int rows[SYSTEM_COUNT];
    unsigned n = visible(g, rows), first;
    int sys = option_sys(g, rows, n);
    if (g->editing) return sys < 0 || edit_key(g, key, sys);
    if (key == KEY_SPACE) { g->refresh = true; return true; }
    if (key == KEY_LEFTCTRL) {
        if (g->sys < 0) return false;
        g->index = 0;
        while (g->index < n && rows[g->index] != g->sys) ++g->index;
        g->sys = -1;
        return true;
    }
    if (g->sys >= 0) n = range(g, g->sys, &first);
    if (key == KEY_UP && g->index) --g->index;
    if (key == KEY_DOWN && g->index + 1 < n) ++g->index;
    if (key == KEY_LEFT) g->index = g->index > FILE_ROWS ? g->index - FILE_ROWS : 0;
    if (key == KEY_RIGHT && n) g->index = g->index + FILE_ROWS < n ? g->index + FILE_ROWS : n - 1;
    if (sys < 0) return true;
    const char *path = selected(g);
    if (key == KEY_LEFTSHIFT) {
        if (!access(MTP, F_OK) || g->scanner) {
            g->notice = "WAIT FOR SCAN OR TURN USB OFF";
        } else {
            g->draft = get_profile(path ? path : systems[sys].id);
            g->system_options = !path;
            g->option = 0;
            g->editing = true;
        }
    }
    if (key == KEY_LEFTALT) {
        if (g->sys < 0) { g->sys = sys; g->index = 0; return true; }
        if (!path) return true;
        if (!access(MTP, F_OK) || g->scanner) {
            g->notice = "WAIT FOR SCAN OR TURN USB OFF";
            return true;
        }
        struct profile p = effective(g, sys, path, NULL, false);
        if (!p.core[0]) { g->notice = "NO COMPATIBLE CORE"; return true; }
        if (strcmp(p.bios, "@") && !pack_valid(p.core, p.bios)) {
            g->notice = "BIOS PACK MISSING OR INCOMPATIBLE";
            return true;
        }
        char aspect[] = {(char)('0' + p.aspect), 0};
        char *args[] = {FLIP_BIN "/flip-helper", "--game", (char *)path, p.core, p.bios, aspect, NULL};
        screen_close();
        FLIP_EXEC_GAME(args[0], args);
        if (!screen_open()) return false;
        g->notice = "CANNOT START FLIP HELPER";
    }
    return true;
}
