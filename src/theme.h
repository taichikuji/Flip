#ifndef FLIP_THEME_H
#define FLIP_THEME_H

#include <stdbool.h>
#include <stdint.h>

enum { THEME_ROWS = 5 };
struct flip_theme {
    const char *id, *label;
    uint32_t ink, muted, text, accent;
};

extern const struct flip_theme themes[];
extern const unsigned theme_count;

unsigned theme_load(void);
bool theme_save(unsigned index);
int theme_find(const char *id);
unsigned theme_read_at(int dir);
bool theme_write_at(int dir, unsigned index);

#endif
