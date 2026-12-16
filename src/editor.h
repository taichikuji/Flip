#ifndef FLIP_EDITOR_H
#define FLIP_EDITOR_H

#include <stdbool.h>
#include <stddef.h>

enum { TEXT_LIMIT = 16384, TEXT_COLS = 48 };

bool text_name(const char *name);
int text_open(int dir, const char *name, char *buffer, size_t *length);
int text_save(int dir, const char *buffer, size_t length);
// Return the start of the next visual line, or SIZE_MAX at end of text.
static inline size_t text_next_line(const char *text, size_t start)
{
    for (size_t i = start; i < start + TEXT_COLS; ++i) {
        if (!text[i]) return (size_t)-1;
        if (text[i] == '\n') return i + 1;
    }
    return start + TEXT_COLS;
}
size_t text_vertical(const char *text, size_t cursor, bool down);
#endif
