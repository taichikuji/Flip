#include "title.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    char title[256], window[TITLE_CELLS + 1];
    const char raw[] = "  Justice.\t      Flower In A Hurricane  ";
    music_label(title, sizeof(title) - 1, raw, sizeof(raw) - 1);
    assert(!strcmp(title, "Justice Flower In A Hurricane"));

    music_title_window(window, title, music_title_offset(strlen(title), 0));
    assert(!strcmp(window, "Justice Flower In"));
    assert(music_title_offset(strlen(title), 1320) == 1);

    size_t overflow = strlen(title) - TITLE_CELLS;
    uint64_t end = 1100 + overflow * TITLE_STEP_MS;
    assert(music_title_offset(strlen(title), end) == overflow);
    music_title_window(window, title, music_title_offset(strlen(title), end + 1000));
    assert(!strcmp(window, "er In A Hurricane"));
    assert(music_title_offset(strlen(title), end + 1320) == 0);

    assert(music_title_offset(TITLE_CELLS, 1000000) == 0);
    music_title_window(window, "ALL STAR", 0);
    assert(!strcmp(window, "ALL STAR"));
    music_label(title, 5, "abcd   ef", 9);
    assert(!strcmp(title, "abcd"));
    music_label(title, 5, "    !!!", 7);
    assert(!*title);
    puts("PASS: long title reaches the full ending and loops; short titles stay still");
}
