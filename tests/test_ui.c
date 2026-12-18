/* Exercise the production bitmap renderer; --bench measures active drawing. */
#ifndef FLIP_SCREEN_SOURCE
#define FLIP_SCREEN_SOURCE "../src/screen.c"
#endif
#include FLIP_SCREEN_SOURCE
#undef NDEBUG
#include <assert.h>
#include <inttypes.h>
#include <time.h>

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
            rect(0, 0, WIDTH, HEIGHT, UI_BLACK);
            ui_text(0, 0, s, WIDTH, small, UI_WHITE);
            for (unsigned y = 0; y < 22; ++y)
                for (unsigned x = 0; x < 32; ++x)
                    hash = (hash ^ pixels[y][x]) * UINT64_C(1099511628211);
        }
    }
    assert(hash == UINT64_C(0x4a4f80df7e264b03));
    printf("font pixels: %016" PRIx64 "\n", hash);
    const char *title = "Dragon Warrior I & II - The Legendary Adventure (English Edition).gb";
    for (unsigned small = 0; small < 2; ++small) {
        for (unsigned limit = 0; limit <= 296; ++limit) {
            rect(0, 0, WIDTH, HEIGHT, UI_BLACK);
            ui_text(12, 0, title, limit, small, UI_WHITE);
            for (unsigned y = 0; y < 22; ++y)
                for (unsigned x = 0; x < WIDTH; ++x)
                    if (x < 12 || x >= 12 + limit) assert(pixels[y][x] == UI_BLACK);
        }
    }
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
