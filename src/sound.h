#ifndef FLIP_SOUND_H
#define FLIP_SOUND_H
#include <stdbool.h>

enum { SOUND_STEP = 5, SOUND_DEFAULT = 50, SOUND_MAX = 100 };
int sound_level(void);
bool sound_apply(int level);
int sound_saved(void);
bool sound_save(int level);
int sound_read_at(int dir);
bool sound_write_at(int dir, int level);
#endif
