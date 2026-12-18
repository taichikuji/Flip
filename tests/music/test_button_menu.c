#define _DEFAULT_SOURCE
#include "button-menu.h"
#include "screen.h"

#undef NDEBUG
#include <assert.h>
#include <fcntl.h>
#include "keypad.h"
#include <string.h>
#include <unistd.h>

static bool saw_failure;
static unsigned frames;

bool screen_music_mapping(const char *const labels[8], unsigned selected, bool failed)
{
    assert(selected < 8 && labels[selected]);
    ++frames;
    saw_failure |= failed;
    return true;
}

static void run(int dir, struct music_map *map, const unsigned short *keys, size_t count)
{
    int p[2];
    assert(pipe(p) == 0);
    for (size_t i = 0; i < count; ++i) {
        struct flip_event input = {.type = EV_KEY, .value = 1, .code = keys[i]};
        assert(write(p[1], &input, sizeof input) == (ssize_t)sizeof input);
    }
    close(p[1]);
    music_map_menu(p[0], dir, map);
    close(p[0]);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    int d = open(argv[1], O_RDONLY | O_DIRECTORY);
    assert(d >= 0);
    struct music_map map = music_default_map;
    const unsigned short save[] = {KEY_DOWN, KEY_RIGHT, KEY_LEFTALT, KEY_LEFTCTRL};
    run(d, &map, save, sizeof save / sizeof save[0]);
    assert(map.action[MUSIC_R1][MUSIC_HOLD] == MUSIC_PREV_ALBUM);
    struct music_map read_map;
    music_map_load(d, &read_map);
    assert(!memcmp(&read_map, &map, sizeof map));

    const unsigned short unchanged[] = {KEY_LEFTCTRL};
    run(d, &map, unchanged, sizeof unchanged / sizeof unchanged[0]);
    assert(!memcmp(&read_map, &map, sizeof map));

    const unsigned short reset[] = {KEY_LEFTSHIFT, KEY_LEFTCTRL};
    run(d, &map, reset, sizeof reset / sizeof reset[0]);
    assert(!memcmp(&map, &music_default_map, sizeof map));
    music_map_load(d, &read_map);
    assert(!memcmp(&read_map, &map, sizeof map));

    const unsigned short failed[] = {KEY_DOWN, KEY_RIGHT, KEY_LEFTALT, KEY_LEFTCTRL, KEY_ENTER};
    run(-1, &map, failed, sizeof failed / sizeof failed[0]);
    assert(saw_failure && !memcmp(&map, &music_default_map, sizeof map));
    saw_failure = false;
    unsigned before = frames;
    int p[2];
    assert(!pipe(p));
    const struct flip_event lost[] = {
        {.type = EV_SYN, .code = SYN_DROPPED},
        {.type = EV_KEY, .code = KEY_LEFTALT, .value = 1},
        {.type = EV_KEY, .code = KEY_DOWN, .value = 1},
        {.type = EV_SYN, .code = SYN_REPORT},
        {.type = EV_KEY, .code = KEY_LEFTCTRL, .value = 1},
        {.type = EV_KEY, .code = KEY_ENTER, .value = 1},
    };
    assert(write(p[1], lost, sizeof lost) == (ssize_t)sizeof lost);
    close(p[1]);
    music_map_menu(p[0], -1, &map);
    close(p[0]);
    assert(!saw_failure && !memcmp(&map, &music_default_map, sizeof map));
    assert(frames == before + 1); // Ignored sync/keys do not repaint the framebuffer.
    close(d);
}
