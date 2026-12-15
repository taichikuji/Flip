#ifndef FLIP_MUSIC_BUTTONS_H
#define FLIP_MUSIC_BUTTONS_H

#include <stdbool.h>
#include <stdint.h>

enum music_key { MUSIC_L1, MUSIC_R1, MUSIC_L2, MUSIC_R2, MUSIC_KEY_COUNT };
enum music_action {
    MUSIC_NONE, MUSIC_PREV_TRACK, MUSIC_NEXT_TRACK, MUSIC_SEEK_BACK,
    MUSIC_SEEK_FORWARD, MUSIC_PREV_ALBUM, MUSIC_NEXT_ALBUM,
    MUSIC_PAUSE, MUSIC_SHUFFLE, MUSIC_ACTION_COUNT
};
enum { MUSIC_TAP, MUSIC_HOLD, MUSIC_GESTURES };
enum { MUSIC_SEEK_SECONDS = 5, MUSIC_HOLD_MS = 450, MUSIC_REPEAT_MS = 350 };

struct music_map { enum music_action action[MUSIC_KEY_COUNT][MUSIC_GESTURES]; };
struct music_press { uint64_t deadline; bool down, held; };

extern const struct music_map music_default_map;
extern const char *const music_key_label[MUSIC_KEY_COUNT];
extern const char *const music_action_label[MUSIC_ACTION_COUNT];

void music_map_load(int folder, struct music_map *map);
bool music_map_save(int folder, const struct music_map *map);
enum music_action music_press_tick(struct music_press *state,
                                   const enum music_action action[MUSIC_GESTURES],
                                   uint64_t now);
enum music_action music_press_event(struct music_press *state,
                                    const enum music_action action[MUSIC_GESTURES],
                                    int value, uint64_t now);

#endif
