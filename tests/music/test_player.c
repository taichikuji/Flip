#define _DEFAULT_SOURCE
#include "player.h"

#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    assert(argc == 2);
    int dfd = open(argv[1], O_RDONLY | O_DIRECTORY);
    assert(dfd >= 0 && mpg123_init() == MPG123_OK);
    struct music_player p;
    const char *const files[] = {"s-22050.mp3", "s-44100.mp3", "s-48000.mp3"};
    const long rates[] = {22050, 44100, 48000};
    for (unsigned i = 0; i < 3; ++i) {
        assert(player_open(&p, dfd, files[i], "null"));
        assert(p.rate == rates[i] && p.channels == (i ? 2 : 1));
        assert(p.duration >= 2 * p.rate);
        assert(player_seek(&p, p.rate));
        assert(llabs(player_position(&p) - p.rate) < 32);
        assert(player_pause(&p, true));
        off_t pos = player_position(&p);
        assert(player_pump(&p) == PLAYER_PLAYING && pos == player_position(&p));
        assert(player_pause(&p, false));
        int status = PLAYER_PLAYING;
        for (unsigned steps = 0; steps < 250 && status == PLAYER_PLAYING; ++steps)
            status = player_pump(&p);
        assert(status == PLAYER_DONE && p.wrote);
        player_close(&p);
    }
    assert(!player_open(&p, dfd, "bad.mp3", "null"));
    assert(!player_open(&p, dfd, ".", "null"));
    mpg123_exit();
    close(dfd);
    puts("PCM open, decode at native rates, pause/seek, EOF and corrupt input: OK");
}
