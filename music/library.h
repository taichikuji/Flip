#ifndef FLIP_MUSIC_LIBRARY_H
#define FLIP_MUSIC_LIBRARY_H
#include <stddef.h>

enum { TRACK_LIMIT = 256, ALBUM_LIMIT = 64, MUSIC_NAME = 256 };
struct music_track {
    unsigned album;
    char name[MUSIC_NAME];
};
struct music_library {
    struct music_track tracks[TRACK_LIMIT];
    char albums[ALBUM_LIMIT][MUSIC_NAME];
    unsigned count, album_count;
};
void music_library_scan(int folder, struct music_library *library);
unsigned music_album_step(const struct music_library *library, unsigned track, int direction);

#endif
