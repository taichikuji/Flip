#define _DEFAULT_SOURCE
#include "player.h"

#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

static size_t frame_size(const struct music_player *p)
{
    return (size_t)p->channels * sizeof(int16_t);
}

bool player_open(struct music_player *p, int folder, const char *name, const char *device)
{
    *p = (struct music_player){.fd = -1};
    /* Allow only a regular local file, not directory/device/FIFO/symlink. */
    p->fd = openat(folder, name, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    struct stat st;
    if (p->fd < 0 || fstat(p->fd, &st) || !S_ISREG(st.st_mode))
        goto fail;

    p->mp3 = mpg123_new(NULL, NULL);
    if (!p->mp3 || mpg123_param(p->mp3, MPG123_ADD_FLAGS, MPG123_QUIET, 0) != MPG123_OK ||
        mpg123_format_none(p->mp3) != MPG123_OK)
        goto fail;
    const long *rates;
    size_t count;
    mpg123_rates(&rates, &count);
    for (size_t i = 0; i < count; ++i)
        if (mpg123_format(p->mp3, rates[i], MPG123_MONO | MPG123_STEREO,
                          MPG123_ENC_SIGNED_16) != MPG123_OK)
            goto fail;
    int encoding;
    if (mpg123_open_fd(p->mp3, p->fd) != MPG123_OK ||
        mpg123_getformat(p->mp3, &p->rate, &p->channels, &encoding) != MPG123_OK ||
        encoding != MPG123_ENC_SIGNED_16 || p->rate <= 0 ||
        (p->channels != 1 && p->channels != 2))
        goto fail;
    p->duration = mpg123_length(p->mp3);

    if (snd_pcm_open(&p->pcm, device, SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK) < 0 ||
        snd_pcm_set_params(p->pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED,
                           (unsigned)p->channels, (unsigned)p->rate, 1, 120000) < 0)
        goto fail;
    return true;
fail:
    player_close(p);
    return false;
}

void player_close(struct music_player *p)
{
    if (p->pcm) {
        snd_pcm_drop(p->pcm);
        snd_pcm_close(p->pcm);
    }
    if (p->mp3)
        mpg123_delete(p->mp3);
    if (p->fd >= 0)
        close(p->fd);
    *p = (struct music_player){.fd = -1};
}

int player_pump(struct music_player *p)
{
    if (!p->mp3 || p->paused)
        return PLAYER_PLAYING;
    if (!p->pending && !p->eof) {
        p->offset = 0;
        int ret = mpg123_read(p->mp3, p->buffer, sizeof p->buffer, &p->pending);
        if (ret == MPG123_NEW_FORMAT) {
            long hz;
            int channels, encoding;
            if (mpg123_getformat(p->mp3, &hz, &channels, &encoding) != MPG123_OK ||
                hz != p->rate || channels != p->channels || encoding != MPG123_ENC_SIGNED_16)
                return PLAYER_ERROR;
        } else if (ret == MPG123_DONE) {
            p->eof = true;
        } else if (ret != MPG123_OK) {
            return PLAYER_ERROR;
        }
    }

    if (p->pending) {
        size_t bytes = frame_size(p);
        if (p->pending % bytes)
            return PLAYER_ERROR;
        snd_pcm_sframes_t written = snd_pcm_writei(p->pcm, p->buffer + p->offset,
                                                  p->pending / bytes);
        if (written == -EAGAIN)
            return PLAYER_PLAYING;
        if (written < 0)
            return snd_pcm_recover(p->pcm, (int)written, 1) < 0 ? PLAYER_ERROR : PLAYER_PLAYING;
        p->wrote |= written > 0;
        p->offset += (size_t)written * bytes;
        p->pending -= (size_t)written * bytes;
    }

    if (!p->pending && p->eof) {
        if (!p->wrote)
            return PLAYER_ERROR;
        int ret = snd_pcm_drain(p->pcm);
        return ret == -EAGAIN ? PLAYER_PLAYING : ret < 0 ? PLAYER_ERROR : PLAYER_DONE;
    }
    return PLAYER_PLAYING;
}

off_t player_position(struct music_player *p)
{
    if (!p->mp3)
        return 0;
    off_t now = mpg123_tell(p->mp3);
    snd_pcm_sframes_t delayed = 0;
    if (snd_pcm_delay(p->pcm, &delayed) < 0 || delayed < 0)
        delayed = 0;
    now -= (off_t)(p->pending / frame_size(p)) + delayed;
    return now > 0 ? now : 0;
}

bool player_seek(struct music_player *p, off_t sample)
{
    if (!p->mp3)
        return false;
    if (sample < 0)
        sample = 0;
    if (p->duration > 0 && sample >= p->duration)
        sample = p->duration - 1;
    if (mpg123_seek(p->mp3, sample, SEEK_SET) < 0)
        return false;
    p->pending = p->offset = 0;
    p->eof = false;
    return snd_pcm_drop(p->pcm) >= 0 && snd_pcm_prepare(p->pcm) >= 0;
}

bool player_pause(struct music_player *p, bool pause)
{
    if (!p->mp3)
        return false;
    if (pause == p->paused)
        return true;
    /* Drop queued ALSA frames and rewind to the audible position on pause. */
    if (pause && !player_seek(p, player_position(p)))
        return false;
    p->paused = pause;
    return true;
}
