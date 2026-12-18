#include "button-menu.h"
#include "../screen.h"

#include <errno.h>
#include "../keypad.h"
#include <string.h>
#include <unistd.h>

void music_map_menu(int keypad, int folder, struct music_map *current)
{
    struct music_map draft = *current;
    unsigned row = 0, col = 0;
    bool save_failed = false, dropped = false, dirty = true;
    for (;;) {
        if (dirty) {
            const char *labels[MUSIC_KEY_COUNT * MUSIC_GESTURES];
            for (unsigned k = 0; k < MUSIC_KEY_COUNT; ++k)
                for (unsigned g = 0; g < MUSIC_GESTURES; ++g)
                    labels[k * MUSIC_GESTURES + g] = music_action_label[draft.action[k][g]];
            if (!screen_music_mapping(labels, row * MUSIC_GESTURES + col, save_failed))
                return;
            dirty = false;
        }

        struct flip_event event;
        ssize_t size;
        do {
            size = read(keypad, &event, sizeof event);
        } while (size < 0 && errno == EINTR);
        if (size != (ssize_t)sizeof event)
            return;
        if (event.type == EV_SYN && event.code == SYN_DROPPED) dropped = true;
        if (event.type == EV_SYN && event.code == SYN_REPORT) dropped = false;
        if (dropped || event.type != EV_KEY || event.value != 1)
            continue;
        switch (event.code) {
        case KEY_UP: row = (row + MUSIC_KEY_COUNT - 1) % MUSIC_KEY_COUNT; break;
        case KEY_DOWN: row = (row + 1) % MUSIC_KEY_COUNT; break;
        case KEY_LEFT: col = MUSIC_TAP; break;
        case KEY_RIGHT: col = MUSIC_HOLD; break;
        case KEY_LEFTALT:
            draft.action[row][col] = (draft.action[row][col] + 1) % MUSIC_ACTION_COUNT;
            break;
        case KEY_LEFTSHIFT: draft = music_default_map; break;
        case KEY_LEFTCTRL:
            if (!memcmp(&draft, current, sizeof draft))
                return;
            if (music_map_save(folder, &draft)) {
                *current = draft;
                return;
            }
            save_failed = true;
            break;
        case KEY_ENTER:
            if (save_failed)
                return; /* Leave with the previous mapping if DATA is unwritable. */
            continue;
        default: continue;
        }
        dirty = true;
    }
}
