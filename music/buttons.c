#define _DEFAULT_SOURCE
#include "buttons.h"

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAP_NAME ".flip-music-buttons"
#define MAP_HEADER "flip-music-buttons-v1\n"

const struct music_map music_default_map = {{
    [MUSIC_L1] = {MUSIC_PREV_TRACK, MUSIC_SEEK_BACK},
    [MUSIC_R1] = {MUSIC_NEXT_TRACK, MUSIC_SEEK_FORWARD},
    [MUSIC_L2] = {MUSIC_NEXT_ALBUM, MUSIC_PREV_ALBUM},
    [MUSIC_R2] = {MUSIC_PAUSE, MUSIC_NONE},
}};
const char *const music_key_label[] = {"L1", "R1", "L2", "R2"};
const char *const music_action_label[] = {
    "NONE", "PREV TRACK", "NEXT TRACK", "BACK 5 SEC", "FWD 5 SEC",
    "PREV ALBUM", "NEXT ALBUM", "PLAY PAUSE", "SHUFFLE",
};
static const char *const ids[] = {
    "none", "prev-track", "next-track", "seek-back", "seek-forward",
    "prev-album", "next-album", "play-pause", "shuffle",
};

void music_map_load(int folder, struct music_map *map)
{
    *map = music_default_map;
    int fd = openat(folder, MAP_NAME, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0)
        return;
    char data[256];
    struct stat st;
    ssize_t n = fstat(fd, &st) == 0 && S_ISREG(st.st_mode)
        ? read(fd, data, sizeof data) : -1;
    close(fd);
    if (n <= 0 || n >= (ssize_t)sizeof data || data[n - 1] != '\n' ||
        memchr(data, 0, (size_t)n))
        return;

    /* Only use a complete, known-version map; partial edits keep defaults. */
    data[n] = '\0';
    if (strncmp(data, MAP_HEADER, sizeof MAP_HEADER - 1))
        return;
    struct music_map loaded;
    char *next = data + sizeof MAP_HEADER - 1;
    for (unsigned k = 0; k < MUSIC_KEY_COUNT; ++k)
        for (unsigned g = 0; g < MUSIC_GESTURES; ++g) {
            char *line = strchr(next, '\n');
            if (!line)
                return;
            *line = '\0';
            unsigned a = 0;
            while (a < MUSIC_ACTION_COUNT && strcmp(next, ids[a]))
                ++a;
            if (a == MUSIC_ACTION_COUNT)
                return;
            loaded.action[k][g] = (enum music_action)a;
            next = line + 1;
        }
    if (!*next)
        *map = loaded;
}

bool music_map_save(int folder, const struct music_map *map)
{
    for (unsigned k = 0; k < MUSIC_KEY_COUNT; ++k)
        for (unsigned g = 0; g < MUSIC_GESTURES; ++g)
            if ((unsigned)map->action[k][g] >= MUSIC_ACTION_COUNT)
                return false;
    char tmp[64];
    snprintf(tmp, sizeof tmp, MAP_NAME ".%ld.tmp", (long)getpid());
    int fd = openat(folder, tmp, O_WRONLY | O_CLOEXEC | O_CREAT | O_EXCL, 0600);
    if (fd < 0)
        return false;
    bool ok = dprintf(fd, MAP_HEADER) > 0;
    for (unsigned k = 0; ok && k < MUSIC_KEY_COUNT; ++k)
        for (unsigned g = 0; ok && g < MUSIC_GESTURES; ++g)
            ok = dprintf(fd, "%s\n", ids[map->action[k][g]]) > 0;
    if (ok)
        ok = fsync(fd) == 0;
    if (close(fd))
        ok = false;
    if (ok && renameat(folder, tmp, folder, MAP_NAME) == 0) {
        /* FAT implementations need not support directory fsync. */
        if (fsync(folder))
            sync();
        return true;
    }
    unlinkat(folder, tmp, 0);
    return false;
}

enum music_action music_press_tick(struct music_press *state,
                                   const enum music_action action[MUSIC_GESTURES],
                                   uint64_t now)
{
    if (!state->down || now < state->deadline)
        return MUSIC_NONE;
    enum music_action value = action[MUSIC_HOLD];
    bool repeat = value == MUSIC_SEEK_BACK || value == MUSIC_SEEK_FORWARD;
    if (state->held && !repeat)
        return MUSIC_NONE;
    state->held = true;
    /* Don't queue catch-up seeks if the application has been stalled. */
    state->deadline = now + MUSIC_REPEAT_MS;
    return value;
}

enum music_action music_press_event(struct music_press *state,
                                    const enum music_action action[MUSIC_GESTURES],
                                    int value, uint64_t now)
{
    if (value == 1 && !state->down)
        *state = (struct music_press){.deadline = now + MUSIC_HOLD_MS, .down = true};
    if (value != 0 || !state->down)
        return MUSIC_NONE;

    /* A delayed poll can miss the threshold until release. Count that as long. */
    enum music_action result = state->held ? MUSIC_NONE :
        action[now >= state->deadline ? MUSIC_HOLD : MUSIC_TAP];
    *state = (struct music_press){0};
    return result;
}
