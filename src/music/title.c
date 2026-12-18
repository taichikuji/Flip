#include "title.h"

#include <ctype.h>
#include <stdbool.h>
#include <string.h>

size_t music_label(char *dst, size_t width, const char *src, size_t limit)
{
    size_t n = 0, cells = 0;
    bool separator = false;
    for (size_t i = 0; i < limit && src[i] && n < width; ++i) {
        unsigned char c = (unsigned char)src[i];
        // The native font also contains two-byte Latin letters such as ñ and é.
        bool latin = c == 0xc3 && i + 1 < limit && ((unsigned char)src[i+1] & 0xc0) == 0x80;
        if (!latin && !(c < 128 && isalnum(c))) {
            separator = n != 0;
            continue;
        }
        if (width - n < 1u + latin + separator) break;
        if (separator) {
            dst[n++] = ' ';
            ++cells;
        }
        dst[n++] = (char)c;
        if (latin) dst[n++] = src[++i];
        ++cells;
        separator = false;
    }
    dst[n] = '\0';
    return cells;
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

// music_label emits only ASCII and complete two-byte sequences.
static const char *advance(const char *s, size_t cells)
{
    while (*s && cells--) s += (unsigned char)*s == 0xc3 ? 2 : 1;
    return s;
}

void music_title_window(char dst[TITLE_BYTES], const char *title, size_t offset)
{
    const char *first = advance(title, offset);
    size_t n = advance(first, TITLE_CELLS) - first;
    memcpy(dst, first, n);
    dst[n] = '\0';
}
