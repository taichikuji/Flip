#define _DEFAULT_SOURCE
#include "buttons.h"

#undef NDEBUG
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    assert(argc == 2);
    int dir = open(argv[1], O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    assert(dir >= 0);
    struct music_map map;
    music_map_load(dir, &map);
    assert(!memcmp(&map, &music_default_map, sizeof map));

    struct music_press p = {0};
    const enum music_action *r1 = map.action[MUSIC_R1];
    assert(music_press_event(&p, r1, 1, 10) == MUSIC_NONE);
    assert(music_press_event(&p, r1, 2, 20) == MUSIC_NONE);
    assert(music_press_event(&p, r1, 0, 40) == MUSIC_NEXT_TRACK);
    assert(music_press_event(&p, r1, 1, 1000) == MUSIC_NONE);
    assert(music_press_tick(&p, r1, 1449) == MUSIC_NONE);
    assert(music_press_tick(&p, r1, 1450) == MUSIC_SEEK_FORWARD);
    assert(music_press_tick(&p, r1, 1799) == MUSIC_NONE);
    assert(music_press_tick(&p, r1, 1800) == MUSIC_SEEK_FORWARD);
    assert(music_press_event(&p, r1, 0, 1801) == MUSIC_NONE);
    const enum music_action *l2 = map.action[MUSIC_L2];
    assert(music_press_event(&p, l2, 1, 1950) == MUSIC_NONE);
    assert(music_press_event(&p, l2, 0, 1990) == MUSIC_SHUFFLE);
    assert(music_press_event(&p, l2, 1, 2000) == MUSIC_NONE);
    assert(music_press_tick(&p, l2, 2450) == MUSIC_PREV_ALBUM);
    assert(music_press_tick(&p, l2, 2900) == MUSIC_NONE);
    assert(music_press_event(&p, l2, 0, 2901) == MUSIC_NONE);
    assert(music_press_event(&p, l2, 1, 3500) == MUSIC_NONE);
    assert(music_press_event(&p, l2, 0, 4000) == MUSIC_PREV_ALBUM);
    const enum music_action *r2 = map.action[MUSIC_R2];
    assert(music_press_event(&p, r2, 1, 4500) == MUSIC_NONE);
    assert(music_press_event(&p, r2, 0, 5000) == MUSIC_NONE);

    // A map already saved by dev13 may still use the old L2 tap.
    map.action[MUSIC_L2][MUSIC_TAP] = MUSIC_NEXT_ALBUM;
    map.action[MUSIC_L1][MUSIC_HOLD] = MUSIC_SHUFFLE;
    map.action[MUSIC_R2][MUSIC_HOLD] = MUSIC_NEXT_ALBUM;
    assert(music_map_save(dir, &map));
    struct music_map read;
    music_map_load(dir, &read);
    assert(!memcmp(&map, &read, sizeof map));
    map.action[MUSIC_R2][MUSIC_HOLD] = MUSIC_ACTION_COUNT;
    assert(!music_map_save(dir, &map));
    music_map_load(dir, &map);
    assert(!memcmp(&map, &read, sizeof map));

    int bad = openat(dir, ".flip-music-buttons", O_WRONLY | O_TRUNC);
    assert(bad >= 0 && write(bad, "broken\n", 7) == 7 && close(bad) == 0);
    music_map_load(dir, &read);
    assert(!memcmp(&read, &music_default_map, sizeof map));
    assert(!unlinkat(dir, ".flip-music-buttons", 0));
    assert(!symlinkat("/dev/null", dir, ".flip-music-buttons"));
    music_map_load(dir, &read);
    assert(!memcmp(&read, &music_default_map, sizeof map));
    puts("Default map, taps, repeat, hold exclusivity, save/load, malformed and symlink fallback: OK");
}
