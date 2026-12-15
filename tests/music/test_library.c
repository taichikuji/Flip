#define _DEFAULT_SOURCE
#include "library.h"

#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void file(int folder, const char *name)
{
    int fd = openat(folder, name, O_WRONLY | O_CREAT | O_EXCL, 0600);
    assert(fd >= 0);
    close(fd);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    int d = open(argv[1], O_RDONLY | O_DIRECTORY);
    assert(d >= 0);
    file(d, "solo.MP3");
    file(d, "notes.txt");
    file(d, ".hidden.mp3");
    assert(mkdirat(d, "Second", 0700) == 0 && mkdirat(d, "First", 0700) == 0);
    assert(symlinkat("solo.MP3", d, "alias.mp3") == 0);
    assert(mkfifoat(d, "fifo.mp3", 0600) == 0);
    file(d, "First/02 song.mp3");
    file(d, "First/01 song.mp3");
    file(d, "Second/03 song.mp3");
    static struct music_library l;
    music_library_scan(d, &l);
    assert(l.count == 4 && l.album_count == 3);
    assert(!strcmp(l.tracks[0].name,"solo.MP3"));
    assert(!strcmp(l.tracks[1].name,"01 song.mp3"));
    assert(!strcmp(l.tracks[3].name,"03 song.mp3"));
    assert(music_album_step(&l, 0, 1) == 1);
    assert(music_album_step(&l, 0, -1) == 3);
    assert(music_album_step(&l, 2, 1) == 3);
    assert(music_album_step(&l, 3, -1) == 1);
    for (unsigned i = 0; i < TRACK_LIMIT; ++i) {
        char name[32];
        snprintf(name, sizeof name, "First/%03u.mp3", i);
        file(d, name);
    }
    music_library_scan(d, &l);
    assert(l.count == TRACK_LIMIT && l.tracks[TRACK_LIMIT - 1].album == 1);
    assert(music_album_step(&l, TRACK_LIMIT - 1, 1) == 0);
    puts("Music folders, filtering, track order and relative album selection: OK");
}
