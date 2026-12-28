/* Exercise the production bitmap renderer; --bench measures active drawing. */
#ifndef FLIP_SCREEN_SOURCE
#define FLIP_SCREEN_SOURCE "../src/screen.c"
#endif
#include FLIP_SCREEN_SOURCE
#undef NDEBUG
#include <assert.h>
#include <inttypes.h>
#include <time.h>

static void expect_hints(unsigned y, const char *const pairs[][2], unsigned count)
{
    uint8_t actual[19][WIDTH];
    memcpy(actual, pixels + y, sizeof actual);
    rect(0, y, WIDTH, 19, INK);
    unsigned x = 12;
    for (unsigned i = 0; i < count; ++i)
        x = ui_hint_at(x, y, pairs[i][0], pairs[i][1]);
    assert(x - 13 <= WIDTH - 10);
    assert(!memcmp(actual, pixels + y, sizeof actual));
}

static void expect_centered(unsigned x, unsigned width, unsigned center, unsigned radius)
{
    unsigned first = HEIGHT, last = 0;
    for (unsigned y = center - radius; y <= center + radius; ++y)
        if (memchr(&pixels[y][x], WHITE, width)) {
            if (y < first) first = y;
            last = y;
        }
    assert(first <= last && first + last >= 2 * center && first + last <= 2 * center + 1);
}

int main(int argc, char **argv)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    for (unsigned small = 0; small < 2; ++small) {
        for (unsigned code = 32; code < 256; ++code) {
            char s[3] = {code, 0, 0};
            if (code >= 128) {
                s[0] = 0xc0 | (code >> 6);
                s[1] = 0x80 | (code & 63);
            }
            rect(0, 0, WIDTH, HEIGHT, INK);
            ui_text(0, 0, s, WIDTH, small, WHITE);
            for (unsigned y = 0; y < 22; ++y)
                for (unsigned x = 0; x < 32; ++x)
                    hash = (hash ^ (pixels[y][x] == WHITE)) * UINT64_C(1099511628211);
        }
    }
    assert(hash == UINT64_C(0x21f41dde12852a43));
    printf("font pixels: %016" PRIx64 "\n", hash);
    const char *title = "Dragon Warrior I & II - The Legendary Adventure (English Edition).gb";
    for (unsigned small = 0; small < 2; ++small) {
        for (unsigned limit = 0; limit <= 296; ++limit) {
            rect(0, 0, WIDTH, HEIGHT, INK);
            ui_text(12, 0, title, limit, small, WHITE);
            for (unsigned y = 0; y < 22; ++y)
                for (unsigned x = 0; x < WIDTH; ++x)
                    if (x < 12 || x >= 12 + limit) assert(pixels[y][x] == INK);
        }
    }
    // Rendering at the bottom right may only touch the remaining canvas.
    rect(0, 0, WIDTH, HEIGHT, INK);
    ui_text(WIDTH-24, HEIGHT-7, "WWWW", WIDTH, false, WHITE);
    for (unsigned y = 0; y < HEIGHT; ++y)
        for (unsigned x = 0; x < WIDTH; ++x)
            if (x < WIDTH-24 || y < HEIGHT-7) assert(pixels[y][x] == INK);
    for (int r = 1; r <= 13; ++r) {
        rect(0, 0, 29, 29, INK);
        ui_circle(14, 14, r, WHITE);
        for (int y = -14; y <= 14; ++y)
            for (int x = -14; x <= 14; ++x)
                assert((pixels[14+y][14+x] == WHITE) == (x*x+y*y <= r*r));
    }

    // The highlight follows the glyph line, not the height of the list row.
    for (unsigned height = 24; height <= 28; height += 2) {
        rect(0, 0, WIDTH, HEIGHT, INK);
        row(40, height, "Ágyp", 276, true);
        unsigned first = HEIGHT, last = 0;
        for (unsigned y = 30; y < 70; ++y)
            if (memchr(pixels[y], CITRUS, WIDTH)) {
                if (y < first) first = y;
                last = y;
            }
        assert(first < last && first + last == 100);
    }

    const char *const labels[] = {"Apps", "All Star", "Night Drive", "Ágyp", "Save options"};
    for (unsigned i = 0; i < sizeof labels / sizeof *labels; ++i) {
        rect(0, 0, WIDTH, HEIGHT, INK);
        row(40, 24, labels[i], 276, false);
        expect_centered(22, 276, 50, 10);
    }
    rect(0, 0, WIDTH, HEIGHT, INK);
    row(40, 24, "Ágyp", ui_width("...", false), false);
    expect_centered(22, 276, 50, 10);

    const char *const mapping[8] = {"None", "None", "None", "Fwd 5 sec",
                                   "None", "None", "None", "None"};
    render_music_mapping(mapping, 2, false);
    expect_centered(190, 107, 103, 12);

    // Apps uses badge hints on both lines, including on a paginated list.
    const struct app_entry apps[APP_ROWS + 1] = {
        {.title = "Music", .description = "Local music player", .icon = APP_MUSIC},
    };
    for (unsigned count = 1; count <= APP_ROWS + 1; count += APP_ROWS) {
        render_apps(apps, count, 0, APPS_LIST, 0, 0, 4, false, NULL, NULL);
        uint8_t footer[19][WIDTH], secondary[19][WIDTH];
        memcpy(footer, pixels + 216, sizeof footer);
        memcpy(secondary, pixels + 195, sizeof secondary);
        rect(0, 216, WIDTH, 24, INK);
        unsigned x = ui_hint(back_hint(), "A", "Run");
        x = ui_hint(x, "X", "Add apps");
        assert(ui_hint(x, "Y", "Scan") - 13 <= WIDTH - 10);
        assert(!memcmp(footer, pixels + 216, sizeof footer));
        rect(0, 216, WIDTH, 24, INK);
        x = ui_hint(12, "Select", "Options");
        if (count > APP_ROWS)
            x = ui_hint(ui_hint(x, "< >", "Page"), "L1/R1", "Initial");
        assert(x - 13 <= WIDTH - 10);
        assert(!memcmp(secondary, pixels + 216, sizeof secondary));
    }

    // Identical prefixes must remain distinguishable on the selected row only.
    for (int games = 0; games <= 1; ++games) {
        struct file_view v = {.folder = "Files", .count = 2, .games = games};
        for (int i = 0; i < 2; ++i) strcpy(v.rows[i].name, title);
        screen_files(&v);
        uint8_t before[52][WIDTH];
        memcpy(before, pixels + 28, sizeof before);
        for (int i = 0; i < 2; ++i) v.rows[i].name[strlen(title)-1] = 'Z';
        screen_files(&v);
        assert(memcmp(before, pixels + 28, 24 * WIDTH));
        assert(!memcmp(before + 28, pixels + 56, 24 * WIDTH));
    }

    // Native help and Explorer use the same legible badges as the launcher.
    struct file_view file = {.folder = "DATA", .count = 1, .more = true};
    strcpy(file.rows[0].name, "Notes.txt");
    screen_files(&file);
    expect_hints(216, (const char *const[][2]){
        {"B", "Back"}, {"A", "Open"}, {"X", "File"}, {"Y", "Folder"}}, 4);
    expect_hints(195, (const char *const[][2]){
        {"Select", "Rename"}, {"< >", "Page"}}, 2);
    file.count = 0;
    screen_files(&file);
    expect_hints(216, (const char *const[][2]){
        {"B", "Back"}, {"X", "New file"}, {"Y", "New folder"}}, 3);
    expect_hints(195, (const char *const[][2]){{"< >", "Page"}}, 1);

    static const char keys[KEY_ROWS][KEY_COLS + 1] = {
        "1234567890-=", "qwertyuiop[]", "asdfghjkl;' ", "zxcvbnm,./  "};
    file.keys = keys;
    file.input = "";
    file.mode = EDIT;
    screen_files(&file);
    expect_hints(101, (const char *const[][2]){
        {"L1", "Shift"}, {"R1", "Del"}, {"X", "Line"}, {"Select", "Nav"}}, 4);
    expect_hints(216, (const char *const[][2]){
        {"B", "Back"}, {"A", "Type"}, {"Y", "Space"}, {"Start", "Save"}}, 4);
    expect_centered(27 + 4*24 - 10, 21, 132 + 2*23, 10); // g
    expect_centered(27 + 11*24 - 10, 21, 132 + 2*23, 10); // space
    file.moving = true;
    screen_files(&file);
    expect_hints(101, (const char *const[][2]){
        {"D-pad", "Move cursor"}, {"Select", "Keyboard"}}, 2);
    file.mode = NEW_FILE;
    screen_files(&file);
    expect_hints(101, (const char *const[][2]){
        {"L1", "Shift"}, {"R1", "Del"}, {"L2/R2", "Move cursor"}}, 3);

    render_guide(0);
    expect_hints(42, (const char *const[][2]){{"D-pad", "Move through lists"}}, 1);
    expect_hints(70, (const char *const[][2]){{"A", "Open"}, {"B", "Back"}}, 2);
    expect_hints(98, (const char *const[][2]){{"Select", "App options"}}, 1);
    expect_hints(126, (const char *const[][2]){{"Start", "Open shutdown menu on Home"}}, 1);
    expect_hints(154, (const char *const[][2]){{"Center", "Toggle the screen"}}, 1);

    const char *const tracks[MUSIC_LIBRARY_ROWS] = {"Music"};
    screen_music_library(tracks, 0, 0, 1, "Album", NULL);
    expect_hints(216, (const char *const[][2]){
        {"B", "Back"}, {"A", "Play"}, {"Start", "Options"}}, 3);
    expect_hints(195, (const char *const[][2]){{"< >", "Change album"}}, 1);

    // The same palette must reach Home and native tools.
    screen_set_theme(theme_find("flip"));
    prepare_colors();
    preview_home(0, 4, false, false);
    assert(rgb[pixels[41][12]] == 0xd9ec86);
    render_menu(0, false, false, false);
    assert(rgb[pixels[41][12]] == 0xd9ec86);
    screen_set_theme(0);

    if (argc == 2 && !strcmp(argv[1], "--bench")) {
        struct file_view v = {.games = true, .options = true, .count = FILE_ROWS,
                              .selected = 2, .charge = 4, .folder = title};
        for (unsigned i = 0; i < FILE_ROWS; ++i) strcpy(v.rows[i].name, title);
        struct timespec start, end;
        assert(!clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &start));
        for (unsigned i = 0; i < 200; ++i) render_games(&v);
        assert(!clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &end));
        double ms = (end.tv_sec - start.tv_sec) * 1000.0 + (end.tv_nsec - start.tv_nsec) / 1000000.0;
        printf("200 long-title frames: %.3f CPU ms\n", ms);
    }
    puts("PASS: bitmap glyphs and text clipping within native framebuffer bounds");
    return 0;
}
