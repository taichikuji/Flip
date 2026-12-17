/* Exercise production scanning, buttons and persistence; capture only the device handoff. */
#define FLIP_RUN "."
#define FLIP_LIBRETRO "."
#define FLIP_EXEC_GAME capture
static int capture(const char *, char *const []);
#include "../src/games.c"
#undef NDEBUG
#include <assert.h>
#include <time.h>

static struct file_view seen;
static char args[4][PATH_CAP];
static unsigned launches;

bool screen_open(void) { return true; }
void screen_close(void) {}
void screen_files(const struct file_view *v) { seen = *v; }

static int capture(const char *file, char *const arg[])
{
    assert(!strcmp(file, "/bin/flip-helper") && !strcmp(arg[1], "--game"));
    for (unsigned i = 0; i < 4; ++i) strcpy(args[i], arg[i + 2]);
    ++launches;
    errno = ENOENT;
    return -1;
}

static void file(const char *name, const char *content)
{
    FILE *f = fopen(name, "w");
    assert(f && fputs(content, f) >= 0 && !fclose(f));
}

static void settled(struct games *g)
{
    for (unsigned i = 0; i < 200; ++i) {
        games_update(g);
        if (!games_scan_pending(g)) return;
        struct timespec delay = {0, 10000000};
        nanosleep(&delay, NULL);
    }
    assert(!"scan timed out");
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
    file("./consoles", "gb\tGame Boy\tgambatte|gearboy|mgba\tgb|dmg\tauto\n"
         "gbc\tGame Boy Color\tgambatte|gearboy|mgba\tgbc|cgb\tauto\n"
         "gba\tGBA\tgpsp|mgba\tgba|agb\tauto\n"
         "nes\tNES / Famicom\tfceumm\tnes\tauto\n"
         "ps1\tPlayStation\tpcsx_rearmed\t-\tauto\n");
    file(OLD_PROFILES, "gb\tgearboy\t-\t-1\n");
    file("./systems", "gearboy\tGearboy\tgb|gbc\ngambatte\tGambatte\tgb|gbc\n"
         "gpsp\tgpSP\tgba|bin\nmgba\tmGBA\tgba|gb|gbc\n"
         "fceumm\tFCEUmm\tnes\npcsx_rearmed\tPS1\tbin|cue\n");
    file("./mgba_libretro.info", "firmware0_path = \"gba_bios.bin\"\n");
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

    struct games *g = games_open();
    assert(g && !g->nroms);
    assert(!strcmp(get_profile("gb").core, "gearboy"));
    assert(!strcmp(effective(g, 1, "Example.gbc", NULL, false).core, "gambatte"));
    settled(g);
    assert(g->nroms == 3 && !g->scanner);
    games_show(g);
    assert(seen.count == 2 && !strcmp(seen.rows[1].name, "GBA"));
    press(g, KEY_DOWN);
    press(g, KEY_LEFTSHIFT); // system default
    press(g, KEY_RIGHT); // gpSP
    press(g, KEY_RIGHT); // mGBA
    press(g, KEY_ENTER);
    assert(!strcmp(get_profile("gba").core, "mgba"));
    assert(!strcmp(get_profile("gb").core, "gearboy")); // migrated without changing the prior choice
    press(g, KEY_LEFTALT);
    assert(seen.count == 2 && !strcmp(seen.rows[1].name, "pokemon emerald"));
    press(g, KEY_DOWN);
    press(g, KEY_LEFTALT);
    assert(launches == 1 && !strcmp(args[0], "gba/pokemon emerald.gba") && !strcmp(args[1], "mgba"));
    press(g, KEY_LEFTSHIFT);
    press(g, KEY_DOWN); // BIOS
    press(g, KEY_RIGHT); // default BIOS
    press(g, KEY_RIGHT); // compatible pack only
    assert(g->npacks == 1 && !strcmp(g->draft.bios, "Pack A"));
    press(g, KEY_DOWN); // aspect
    press(g, KEY_LEFT); // inherited -> fill
    press(g, KEY_ENTER);
    press(g, KEY_LEFTALT);
    assert(launches == 2 && !strcmp(args[2], "Pack A") && !strcmp(args[3], "2"));
    press(g, KEY_UP);
    press(g, KEY_LEFTALT);
    assert(launches == 3 && !strcmp(args[0], "gba/Other.GBA") &&
           !strcmp(args[2], "@") && !strcmp(args[3], "0"));

    press(g, KEY_SPACE); // manual rescan
    file(DATA "/ROMs/Test.nes", "rom");
    settled(g);
    assert(g->nroms == 4 && !strcmp(get_profile("gba/pokemon emerald.gba").bios, "Pack A"));
    games_close(g);
    struct profile unsupported = {.core = "fceumm", .bios = "Missing", .aspect = -1};
    assert(save_profile("gba/Other.GBA", unsupported));
    g = games_open(); // fresh process / cached index before scanning
    assert(g && g->nroms == 4);
    struct profile fallback = effective(g, 2, "gba/Other.GBA", NULL, false);
    assert(!strcmp(fallback.core, "mgba") && !strcmp(fallback.bios, "@"));
    games_resume(g, "gba/pokemon emerald.gba", "0");
    assert(!g->refresh && !strcmp(selected(g), "gba/pokemon emerald.gba"));
    file(MTP, "");
    press(g, KEY_LEFTALT);
    assert(launches == 3);
    file(DATA "/ROMs/new.gbc", "rom");
    assert(!unlink(MTP));
    file(GENERATION, ""); // flip-usb writes this after sync and detach
    settled(g);
    assert(g->nroms == 5 && !strcmp(selected(g), "gba/pokemon emerald.gba"));
    press(g, KEY_LEFTSHIFT);
    press(g, KEY_UP); // RESET
    press(g, KEY_LEFTALT);
    assert(!get_profile("gba/pokemon emerald.gba").bios[0]);
    assert(!strcmp(get_profile("gba").core, "mgba"));
    games_close(g);
    puts("PASS: console-first cache, rescan, MTP, profiles, BIOS compatibility, restore and launch args");
}
