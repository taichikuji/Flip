/* Exercise production scanning, buttons and persistence; capture only the device handoff. */
#define FLIP_RUN "."
#define FLIP_LIBRETRO "."
#define FLIP_EXEC_GAME capture
#define FLIP_CPU_CLOCK_RATE "./cpu-clock"
static int capture(const char *, char *const []);
#define _POSIX_C_SOURCE 200809L
#include <string.h>
static int fail_copy;
#define strdup(s) (fail_copy && !--fail_copy ? NULL : strdup(s))
#include "../src/games.c"
#undef strdup
#undef NDEBUG
#include <assert.h>
#include <time.h>

static struct file_view seen;
static char args[5][PATH_CAP];
static unsigned launches, starting_frames;

bool screen_open(void) { return true; }
void screen_close(void) {}
bool screen_status(const char *title, const char *line)
{
    assert(!strcmp(title, "GAMES") && !strcmp(line, "STARTING GAME..."));
    ++starting_frames;
    return true;
}
void screen_files(const struct file_view *v) { seen = *v; }

static int capture(const char *file, char *const arg[])
{
    assert(!strcmp(file, "/bin/flip-helper") && !strcmp(arg[1], "--game"));
    if (arg[7]) {
        assert(!strcmp(arg[7], "--boot") && !strcmp(arg[2], "Sample.gb"));
        assert(starting_frames == launches);
        assert(!rename(CACHE ".saved", CACHE));
        errno = ENOENT;
        return -1;
    }
    assert(starting_frames == launches + 1);
    for (unsigned i = 0; i < 5; ++i) strcpy(args[i], arg[i + 2]);
    ++launches;
    errno = ENOENT;
    return -1;
}

static void file(const char *name, const char *content)
{
    FILE *f = fopen(name, "w");
    assert(f && fputs(content, f) >= 0 && !fclose(f));
}

static void remember(struct games *g, char *path)
{
    if (!lock_data()) return;
    assert(atomic_save(RECENT, write_recent, path));
    rmdir(USB_LOCK);
    load_recent(g);
}

static void settle_scan(struct games *g, unsigned *home)
{
    for (unsigned i = 0; i < 200; ++i) {
        games_update(g, home);
        if (!games_scan_pending(g)) return;
        struct timespec delay = {0, 10000000};
        nanosleep(&delay, NULL);
    }
    assert(!"scan timed out");
}
static void settled(struct games *g)
{
    settle_scan(g, NULL);
}

static void press(struct games *g, int key)
{
    assert(games_key(g, key));
    games_show(g);
}

int main(int argc, char **argv)
{
    assert(argc == 2 && !chdir(argv[1]));
    assert(!mkdir(DATA, 0755) && !mkdir(DATA "/ROMs", 0755));
    assert(!mkdir(DATA "/ROMs/gba", 0755) && !mkdir(DATA "/BIOS", 0755));
    file(MOUNTED, "");
    file("./consoles", "gb\tGame Boy\tgambatte|gearboy|mgba\tgb|dmg\tauto\tsoft\n"
         "gbc\tGame Boy Color\tgambatte|gearboy|mgba\tgbc|cgb\tauto\tsoft\n"
         "gba\tGBA\tgpsp|mgba\tgba|agb\tauto\tmix\n"
         "nes\tNES / Famicom\tfceumm\tnes\tauto\tpixel\n"
         "ps1\tPlayStation\tpcsx_rearmed\t-\tauto\n"
         "megadrive\tMega Drive\tpicodrive\tmd\tauto\n");
    assert(!mkdir(CONFIG, 0755));
    file(PROFILES, "[gb]\ncore=gearboy\n");
    file("./systems", "gearboy\tGearboy\tgb|gbc\ngambatte\tGambatte\tgb|gbc\n"
         "gpsp\tgpSP\tgba|bin\nmgba\tmGBA\tgba|gb|gbc\n"
         "fceumm\tFCEUmm\tnes\npcsx_rearmed\tPS1\tbin|cue\n");
    file("./mgba_libretro.info", "firmware0_path = \"gba_bios.bin\"\n");
    file(DATA "/ROMs/nes", "existing path");
    file(DATA "/ROMs/Sample.gb", "rom");
    file(DATA "/ROMs/gba/pokemon emerald.gba", "rom");
    file(DATA "/ROMs/ambiguous.bin", "rom");
    file(DATA "/ROMs/gba/Other.GBA", "rom");
    file(DATA "/ROMs/gba/.hidden.gba", "rom");
    file(DATA "/ROMs/gba/foreign.txt", "rom");
    assert(!symlink("Other.GBA", DATA "/ROMs/gba/link.gba"));
    assert(!mkdir(DATA "/BIOS/Pack A", 0755));
    assert(!mkdir(DATA "/BIOS/unrelated", 0755));
    file(DATA "/BIOS/Pack A/gba_bios.bin", "mock");
    file(DATA "/BIOS/unrelated/scph1001.bin", "mock");

    file(FLIP_CPU_CLOCK_RATE, "600000000\n");
    struct games *g = games_open(false);
    assert(g && !g->nroms);
    assert(!strcmp(get_profile("gb").core, "gearboy"));
    assert(!strcmp(effective(g, 1, "Example.gbc", NULL, false).core, "gambatte"));
    assert(effective(g, 0, "Sample.gb", NULL, false).aspect == DISPLAY_SOFT);
    assert(effective(g, 1, "Example.gbc", NULL, false).aspect == DISPLAY_SOFT);
    assert(effective(g, 3, "Example.nes", NULL, false).aspect == DISPLAY_PIXEL);
    struct profile shared = {.core = "mgba", .aspect = -1};
    assert(effective(g, 0, "Sample.gb", &shared, false).aspect == DISPLAY_SOFT);
    assert(effective(g, 2, "Other.gba", &shared, false).aspect == DISPLAY_MIX);
    shared.aspect = DISPLAY_DEFAULT;
    assert(effective(g, 2, "Other.gba", &shared, false).aspect == DISPLAY_DEFAULT);
    assert(!display_available(0, DISPLAY_MIX) && display_available(0, DISPLAY_SOFT));
    unsigned home = 0;
    settle_scan(g, &home);
    assert(home == 0);
    assert(g->nroms == 3 && !g->scanner);
    unsigned first;
    assert(range(g, 0, &first) == 1 && first == 0);
    assert(range(g, 1, &first) == 0 && first == 1);
    assert(range(g, 2, &first) == 2 && first == 1);
    struct stat created;
    assert(!stat(DATA "/ROMs/ps1", &created) && S_ISDIR(created.st_mode));
    assert(!stat(DATA "/ROMs/gb", &created) && S_ISDIR(created.st_mode));
    assert(!stat(DATA "/ROMs/nes", &created) && S_ISREG(created.st_mode));
    assert(access(DATA "/ROMs/megadrive", F_OK) == -1 && errno == ENOENT);
    games_home_show(g, 1, 4, false, false);
    assert(seen.console && !strcmp(seen.rows[1].name, "GBA"));
    assert(games_home_options(g, 1) && g->system_options);
    press(g, KEY_RIGHT); // gpSP
    press(g, KEY_RIGHT); // mGBA
    assert(games_home_focus(g) == 1 && !games_key(g, KEY_ENTER));
    assert(!strcmp(get_profile("gba").core, "mgba"));
    assert(!strcmp(get_profile("gb").core, "gearboy"));
    assert(games_home_enter(g, 1));
    games_show(g);
    assert(seen.count == 2 && !strcmp(seen.rows[1].name, "pokemon emerald"));
    press(g, KEY_DOWN);
    press(g, KEY_LEFTALT);
    assert(launches == 1 && !strcmp(args[0], "gba/pokemon emerald.gba") &&
           !strcmp(args[1], "mgba") && !strcmp(args[3], "4"));
    press(g, KEY_LEFTSHIFT);
    press(g, KEY_DOWN); // BIOS
    press(g, KEY_RIGHT); // default BIOS
    press(g, KEY_RIGHT); // compatible pack only
    assert(g->npacks == 1 && !strcmp(g->draft.bios, "Pack A"));
    press(g, KEY_DOWN); // aspect
    press(g, KEY_LEFT); // inherited -> Soft Aspect
    assert(g->draft.aspect == DISPLAY_SOFT);
    press(g, KEY_LEFT); // Mix (GBA only)
    assert(g->draft.aspect == DISPLAY_MIX && !strcmp(seen.rows[2].name, "Display: GBA Mix (3:2)"));
    press(g, KEY_LEFT); // native pixels
    assert(g->draft.aspect == DISPLAY_PIXEL);
    press(g, KEY_LEFT); // fill
    press(g, KEY_DOWN); // shared core CPU
    press(g, KEY_LEFT); // system -> 720
    assert(!strcmp(seen.rows[3].name, "CPU: 720 MHz (core)"));
    press(g, KEY_ENTER);
    assert(core_cpu_mhz("mgba") == 720 && core_cpu_mhz("gpsp") == 0);
    press(g, KEY_LEFTALT);
    assert(launches == 2 && !strcmp(args[2], "Pack A") && !strcmp(args[3], "2") && !strcmp(args[4], "720"));
    press(g, KEY_UP);
    press(g, KEY_LEFTALT);
    assert(launches == 3 && !strcmp(args[0], "gba/Other.GBA") &&
           !strcmp(args[2], "@") && !strcmp(args[3], "4") && !strcmp(args[4], "720"));

    press(g, KEY_SPACE); // manual rescan
    file(DATA "/ROMs/Test.nes", "rom");
    settled(g);
    assert(g->nroms == 4 && !strcmp(get_profile("gba/pokemon emerald.gba").bios, "Pack A"));
    games_close(g);
    struct profile unsupported = {.core = "fceumm", .bios = "Missing", .aspect = -1};
    assert(save_profile("gba/Other.GBA", unsupported, NULL, -1));
    g = games_open(false); // fresh process / cached index before scanning
    assert(g && g->nroms == 4);
    struct profile fallback = effective(g, 2, "gba/Other.GBA", NULL, false);
    assert(!strcmp(fallback.core, "mgba") && !strcmp(fallback.bios, "@"));
    games_resume(g, "gba/pokemon emerald.gba", "0");
    assert(!g->refresh && !strcmp(selected(g), "gba/pokemon emerald.gba"));
    file(MTP, "");
    assert(!rmdir(DATA "/ROMs/ps1"));
    press(g, KEY_SPACE);
    assert(!games_update(g, NULL) && access(DATA "/ROMs/ps1", F_OK) == -1);
    press(g, KEY_LEFTALT);
    assert(launches == 3 && starting_frames == 3);
    file(DATA "/ROMs/new.gbc", "rom");
    assert(!unlink(MTP));
    file(GENERATION, ""); // flip-usb writes this after sync and detach
    settled(g);
    assert(g->nroms == 5 && !strcmp(selected(g), "gba/pokemon emerald.gba"));
    assert(!stat(DATA "/ROMs/ps1", &created) && S_ISDIR(created.st_mode));
    press(g, KEY_LEFTSHIFT);
    press(g, KEY_UP); // RESET
    press(g, KEY_LEFTALT);
    assert(!get_profile("gba/pokemon emerald.gba").bios[0]);
    assert(core_cpu_mhz("mgba") == 720); // resetting a game cannot reset every game
    assert(!strcmp(get_profile("gba").core, "mgba"));
    games_close(g);
    // MTP may finish after the previous launcher exited, before the next
    // launcher learns of the marker. A cached index is not proof of freshness.
    file(DATA "/ROMs/late.gb", "rom");
    file(GENERATION, "");
    g = games_open(false);
    assert(g && g->nroms == 5);
    games_resume(g, "gba/pokemon emerald.gba", "0");
    settled(g);
    assert(g->nroms == 6 && !strcmp(selected(g), "gba/pokemon emerald.gba"));
    assert(access(GENERATION, F_OK) == -1 && errno == ENOENT);
    games_close(g);
    g = games_open(false);
    games_resume(g, "gba/pokemon emerald.gba", "0");
    assert(!games_update(g, NULL) && !games_scan_pending(g));
    games_close(g);
    assert(!unlink(DATA "/ROMs/late.gb"));
    file(DATA "/ROMs/ps1/Game.cue",
         "\xef\xbb\xbf" "FILE \"./Game (Track 1).bin\" BINARY\r\n"
         "  TRACK 01 MODE2/2352\r\n  TRACK 02 AUDIO\r\n"
         "FILE Audio.BIN BINARY\r\n  TRACK 03 AUDIO\r\n"
         "FILE Audio.BIN BINARY\r\n  TRACK 04 AUDIO\r\n");
    file(DATA "/ROMs/ps1/Game (Track 1).bin", "track");
    file(DATA "/ROMs/ps1/Audio.BIN", "track");
    file(DATA "/ROMs/ps1/Standalone.bin", "rom");
    file(DATA "/ROMs/ps1/Broken.cue",
         "FILE Keep.bin BINARY\n TRACK 01 AUDIO\n"
         "FILE Missing.bin BINARY\n TRACK 02 AUDIO\n");
    file(DATA "/ROMs/ps1/Keep.bin", "rom");
    file(DATA "/ROMs/ps1/Foreign.cue",
         "FILE DoNotHide.bin BINARY\n TRACK 01 AUDIO\n"
         "FILE ../gba/Foreign.bin BINARY\n TRACK 02 AUDIO\n");
    file(DATA "/ROMs/ps1/DoNotHide.bin", "rom");
    file(DATA "/ROMs/gba/Foreign.bin", "rom");
    g = games_open(false);
    g->refresh = true;
    settled(g);
    assert(g->nroms == 12); // Five previous entries, six PS1 entries, one unreferenced GBA BIN.
    for (unsigned i = 0; i < g->nroms; ++i) {
        assert(strcmp(g->roms[i].path, "ps1/Game (Track 1).bin"));
        assert(strcmp(g->roms[i].path, "ps1/Audio.BIN"));
    }
    games_resume(g, "gba/pokemon emerald.gba", "0");
    // Fail while rebuilding the in-memory list, then retry from the same ROM.
    press(g, KEY_SPACE);
    assert(games_update(g, NULL) && games_scan_pending(g));
    fail_copy = 2;
    settled(g);
    assert(!g->nroms && !g->nrecent && g->notice && !selected(g));
    press(g, KEY_SPACE);
    settled(g);
    assert(g->nroms == 12 && !strcmp(selected(g), "gba/pokemon emerald.gba"));
    struct stat cached, reopened;
    assert(!stat(CACHE, &cached));
    games_release_cache(g);
    games_release_cache(g); // Empty catalogs and repeated app launches are safe.
    assert(!g->roms && !g->nroms && !g->refresh);
    assert(!range(g, 2, &first) && first == 0);
    assert(!games_update(g, NULL) && !g->roms && !games_scan_pending(g));
    games_show(g); // Reopen the index only when Games is displayed.
    assert(g->nroms == 12 && !strcmp(selected(g), "gba/pokemon emerald.gba"));
    assert(!stat(CACHE, &reopened) && cached.st_ino == reopened.st_ino &&
           cached.st_mtim.tv_sec == reopened.st_mtim.tv_sec &&
           cached.st_mtim.tv_nsec == reopened.st_mtim.tv_nsec);
    games_release_cache(g);
    file(DATA "/ROMs/after-app.gb", "rom");
    file(GENERATION, "");
    settled(g); // MTP/worker completion must not bring the index back into Apps.
    assert(!g->roms && !g->nroms);
    games_show(g);
    assert(g->nroms == 13 && !strcmp(selected(g), "gba/pokemon emerald.gba"));
    assert(!strcmp(get_profile("gba").core, "mgba"));
    games_close(g);
    // Home uses only the existing catalog: no empty systems or dead collections.
    file(RECENT, "");
    g = games_open(false);
    int consoles[SYSTEM_COUNT];
    unsigned nc = visible(g, consoles);
    assert(games_home_count(g) == nc + 2);
    assert(!strcmp(games_home_title(g, nc), "Apps"));
    assert(!strcmp(games_home_title(g, nc + 1), "Settings"));
    assert(strcmp(games_home_title(g, 0), "Recently Played"));
    assert(games_home_enter(g, 0));
    games_show(g);
    assert(!strcmp(seen.folder, "Game Boy") && seen.count);
    unsigned focus = games_home_focus(g);
    assert(!games_key(g, KEY_LEFTCTRL) && focus == 0);

    // Journal bound, deduplication and launch order survive a fresh process.
    for (unsigned i = 0; i < g->nroms; ++i) remember(g, g->roms[i].path);
    assert(g->nrecent == RECENT_LIMIT);
    remember(g, "Sample.gb");
    remember(g, "Sample.gb");
    assert(g->nrecent == RECENT_LIMIT && !strcmp(g->roms[g->recent[0]].path, "Sample.gb"));
    games_close(g);
    // The catalog becomes available only after the direct handoff fails.
    file(AUTOSTART, "");
    assert(!rename(CACHE, CACHE ".saved"));
    g = games_open(true);
    assert(!unlink(AUTOSTART));
    assert(g->nrecent == RECENT_LIMIT && !strcmp(games_home_title(g, 0), "Recently Played"));
    assert(!games_home_options(g, 0)); // Recently Played
    assert(!games_home_options(g, games_home_count(g) - 2)); // Apps
    assert(!games_home_options(g, games_home_count(g) - 1)); // Settings
    file(MTP, "");
    assert(!games_home_options(g, 1) && g->notice && !g->editing);
    assert(!unlink(MTP));
    assert(games_home_options(g, 1) && games_home_focus(g) == 1);
    assert(!selected(g) && !strcmp(g->draft.core, "gearboy"));
    press(g, KEY_RIGHT);
    assert(!games_key(g, KEY_LEFTCTRL) && !strcmp(get_profile("gb").core, "gearboy"));
    assert(games_home_enter(g, 0) && !strcmp(selected(g), "Sample.gb"));
    games_show(g);
    assert(!strcmp(seen.folder, "Recently Played") && !strcmp(seen.rows[0].name, "Sample"));
    press(g, KEY_DOWN);
    char recent_path[PATH_CAP];
    strcpy(recent_path, selected(g));
    press(g, KEY_LEFTALT); // actual argv capture; exec failure remains on that ROM
    assert(!strcmp(selected(g), recent_path) && g->index == 1);
    assert(!strcmp(seen.notice, "CANNOT START FLIP HELPER"));
    games_close(g);
    g = games_open(false);
    assert(!strcmp(g->roms[g->recent[0]].path, "Sample.gb"));
    remember(g, recent_path);
    games_resume(g, recent_path, "0");
    assert(g->recent_view && !strcmp(selected(g), recent_path) && g->index == 0);
    assert(!games_key(g, KEY_LEFTCTRL));
    assert(games_home_enter(g, 0));
    games_close(g);
    g = games_open(false);
    games_resume(g, recent_path, "RETROARCH STOPPED: SIGNAL 11");
    assert(!strcmp(selected(g), recent_path) && !strcmp(g->notice, "RETROARCH STOPPED: SIGNAL 11"));
    games_close(g);
    unsetenv("FLIP_RECENT_VIEW");

    // Missing files are omitted even with a stale catalog and no scan.
    assert(!unlink(DATA "/ROMs/Sample.gb"));
    g = games_open(false);
    for (unsigned i = 0; i < g->nrecent; ++i)
        assert(strcmp(g->roms[g->recent[i]].path, "Sample.gb"));
    assert(g->nrecent == RECENT_LIMIT - 1);
    games_close(g);

    // A background scan can move the selected row while Home is open.
    file(RECENT, "");
    file(CACHE, "gb\tSample.gb\ngba\tOther.gba\n");
    g = games_open(false);
    home = 1;
    assert(!strcmp(games_home_title(g, home), "GBA"));
    settle_scan(g, &home); // Game Boy Color now precedes GBA.
    assert(!strcmp(games_home_title(g, home), "GBA"));
    assert(games_home_enter(g, home) && g->sys == 2);
    games_close(g);
    for (unsigned tail = 1; tail <= 2; ++tail) {
        if (tail == 1) assert(!unlink(DATA "/ROMs/Test.nes")); // shrink
        else file(CACHE, "gb\ta.gb\n"); // grow
        g = games_open(false);
        unsigned previous = games_home_count(g);
        home = previous - tail;
        settle_scan(g, &home);
        assert(previous != games_home_count(g));
        assert(home == games_home_count(g) - tail);
        games_close(g);
    }

    // A previous match cannot authorize another console, a different
    // suffix, or an invalid path. A dotted directory is not an extension.
    file(CACHE, "gb\ta.gb\nnes\tb.gb\ngb\tc.nes\ngb\t../d.gb\n"
                "gb\tfolder.gb/noext\ngb\tfolder.gb/e.gb\nnes\tf.nes\n");
    g = games_open(false);
    assert(g && g->nroms == 3 && !strcmp(g->roms[0].path, "a.gb"));
    assert(!strcmp(g->roms[1].path, "folder.gb/e.gb") && !strcmp(g->roms[2].path, "f.nes"));
    games_close(g);

    // Sort by basename, then by full path for case-insensitive ties. The
    // last slash can be beyond byte 255 even with valid directory names.
    char deep[PATH_CAP], catalog[PATH_CAP + 80];
    snprintf(deep, sizeof deep, "%0150d/%0150d/Alpha.gb", 1, 2);
    snprintf(catalog, sizeof catalog, "gb\tz/alpha.gb\ngb\tBeta.gb\ngb\t%s\n", deep);
    file(CACHE, catalog);
    g = games_open(false);
    assert(g && games_home_enter(g, 0));
    games_show(g);
    assert(seen.count == 3 && !strcmp(selected(g), deep));
    assert(!strcmp(seen.rows[0].name, "Alpha") && !strcmp(seen.rows[1].name, "alpha"));
    assert(!strcmp(seen.rows[2].name, "Beta"));
    games_close(g);

    for (unsigned count = ROM_LIMIT - 1; count <= ROM_LIMIT + 1; ++count) {
        FILE *cache = fopen(CACHE, "w");
        assert(cache);
        for (unsigned i = 0; i < count; ++i) fprintf(cache, "gb\t%u.gb\n", i);
        assert(!fclose(cache));
        g = games_open(false);
        assert(g->nroms == (count < ROM_LIMIT ? count : ROM_LIMIT));
        games_home_show(g, 0, 4, false, false);
        assert(count < ROM_LIMIT ? !seen.notice : seen.notice && strstr(seen.notice, "4096"));
        assert(games_home_enter(g, 0));
        games_show(g);
        assert(count < ROM_LIMIT ? !seen.notice : seen.notice && strstr(seen.notice, "4096"));
        games_close(g);
    }

    // Absent DATA must not create fallback history outside the mounted volume.
    struct stat journal;
    assert(!stat(RECENT, &journal) && !unlink(MOUNTED));
    g = games_open(false);
    assert(!g->nroms && !g->nrecent && games_home_count(g) == 2);
    assert(!strcmp(games_home_title(g, 0), "Apps"));
    assert(!strcmp(games_home_title(g, 1), "Settings"));
    assert(!games_home_enter(g, 0));
    remember(g, recent_path);
    assert(!stat(RECENT, &reopened) && journal.st_ino == reopened.st_ino);
    games_close(g);
    puts("PASS: Home navigation, bounded persistent recents, dedup/order, missing ROMs and absent DATA");
    puts("PASS: console/recents selection restored after normal return, signal and exec failure");
    puts("PASS: installed folders preserve existing paths; only complete CUEs hide their BIN tracks");
    puts("PASS: console-first cache, rescan, MTP, profiles, BIOS compatibility, restore and launch args");
}
