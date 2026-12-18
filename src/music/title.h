#ifndef FLIP_MUSIC_TITLE_H
#define FLIP_MUSIC_TITLE_H
#include <stddef.h>
#include <stdint.h>

enum { TITLE_CELLS = 17, TITLE_BYTES = 2 * TITLE_CELLS + 1, TITLE_STEP_MS = 220 };
// Returns the number of display cells, excluding the terminating NUL.
size_t music_label(char *dst, size_t width, const char *src, size_t limit);
size_t music_title_offset(size_t length, uint64_t elapsed);
void music_title_window(char dst[TITLE_BYTES], const char *title, size_t offset);
#endif
