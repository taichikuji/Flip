#ifndef FLIP_MUSIC_PLAYER_H
#define FLIP_MUSIC_PLAYER_H

#include <alsa/asoundlib.h>
#include <mpg123.h>
#include <stdbool.h>

struct music_player {
    snd_pcm_t *pcm;
    mpg123_handle *mp3;
    int fd;
    long rate;
    int channels;
    off_t duration;
    unsigned char buffer[8192];
    size_t pending, offset;
    bool paused, eof, wrote;
};

enum { PLAYER_PLAYING, PLAYER_DONE, PLAYER_ERROR };
bool player_open(struct music_player *p, int folder, const char *name, const char *device);
void player_close(struct music_player *p);
int player_pump(struct music_player *p);
off_t player_position(struct music_player *p);
bool player_seek(struct music_player *p, off_t sample);
bool player_pause(struct music_player *p, bool pause);

#endif
