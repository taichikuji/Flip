#include "title.h"

#include <ctype.h>
#include <stdbool.h>
#include <string.h>

void music_label(char *dst, size_t width, const char *src, size_t limit)
{
    size_t n = 0;
    bool separator = false;
    for (size_t i = 0; i < limit && src[i] && n < width; ++i) {
        unsigned char c = (unsigned char)src[i];
        if (c < 128 && isalnum(c)) {
            // Compress spaces and unsupported glyphs, rather than scrolling a gap.
            if (separator && n) {
                if (width - n < 2)
                    break;
                dst[n++] = ' ';
            }
            dst[n++] = (char)toupper(c);
            separator = false;
        } else {
            separator = true;
        }
    }
    dst[n] = '\0';
}

size_t music_title_offset(size_t length, uint64_t elapsed)
{
    if (length <= TITLE_CELLS)
        return 0;
    size_t overflow = length - TITLE_CELLS;
    // Pause on the first and last windows to let the full title be read.
    const unsigned lead = 1100, tail = 1320;
    uint64_t moving = overflow * TITLE_STEP_MS;
    uint64_t phase = elapsed % (lead + moving + tail);
    if (phase < lead)
        return 0;
    if (phase >= lead + moving)
        return overflow;
    return (size_t)((phase - lead) / TITLE_STEP_MS);
}

void music_title_window(char dst[TITLE_CELLS + 1], const char *title, size_t offset)
{
    size_t n = strnlen(title + offset, TITLE_CELLS);
    memcpy(dst, title + offset, n);
    dst[n] = '\0';
}
