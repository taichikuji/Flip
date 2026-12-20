#define _DEFAULT_SOURCE
#include "button-menu.h"
#include "library.h"
#include "player.h"
#include "title.h"
#include "../keypad.h"
#include "../screen.h"
#include "../theme.h"

#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <limits.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <time.h>
#include <unistd.h>

#define DATA "/run/flip-data"
#define PCM "plughw:0,0"
#define BRIGHTNESS "/sys/class/backlight/backlight/brightness"
enum { LIBRARY, PLAYING, OPTIONS };
static struct music_library library;
static struct music_map map;
static struct music_press press[MUSIC_KEY_COUNT];
static struct music_player player = {.fd = -1};
static unsigned view, selected, option, random_state;
static bool shuffle, dark, dirty = true;
static int folder, data;
static const char *notice;
static char track_title[MUSIC_NAME], track_artist[34];
static size_t title_length;
static uint64_t title_started;

static uint64_t millis(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static void read_track_labels(const struct music_track *track)
{
    title_length = music_label(track_title, sizeof(track_title) - 1, track->name, strlen(track->name) - 4);
    const char *album = library.albums[track->album];
    music_label(track_artist, sizeof(track_artist) - 1, album, strlen(album));
    mpg123_id3v1 *v1;
    mpg123_id3v2 *v2;
    if (mpg123_id3(player.mp3, &v1, &v2) == MPG123_OK && v2) {
        char tagged[MUSIC_NAME];
        if (v2->title && v2->title->p && v2->title->fill) {
            size_t cells = music_label(tagged, sizeof(tagged) - 1, v2->title->p, v2->title->fill - 1);
            if (cells) {
                strcpy(track_title, tagged);
                title_length = cells;
            }
        }
        if (v2->artist && v2->artist->p && v2->artist->fill) {
            music_label(tagged, sizeof(track_artist) - 1, v2->artist->p, v2->artist->fill - 1);
            if (*tagged)
                strcpy(track_artist, tagged);
        }
    }
    if (!title_length) {
        strcpy(track_title, "Untitled");
        title_length = strlen(track_title);
    }
    title_started = millis();
}

static bool start(unsigned track)
{
    if (track >= library.count)
        return false;
    player_close(&player);
    selected = track;
    const struct music_track *item = &library.tracks[track];
    int album = item->album
        ? openat(folder, library.albums[item->album], O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)
        : folder;
    bool ok = album >= 0 && player_open(&player, album, item->name, PCM);
    if (album >= 0 && album != folder) close(album);
    if (ok)
        read_track_labels(item);
    view = ok ? PLAYING : LIBRARY;
    notice = ok ? NULL : "Cannot play this file";
    dirty = true;
    return ok;
}

static unsigned next_track(int direction)
{
    unsigned count = library.count;
    if (direction > 0 && shuffle && count > 1)
        return (selected + 1 + rand_r(&random_state) % (count - 1)) % count;
    return (selected + (direction > 0 ? 1 : count - 1)) % count;
}

static void action(enum music_action a)
{
    if (view != PLAYING || !library.count)
        return;
    if (a != MUSIC_NONE) dirty = true;
    switch (a) {
    case MUSIC_PREV_TRACK: start(next_track(-1)); break;
    case MUSIC_NEXT_TRACK: start(next_track(1)); break;
    case MUSIC_PAUSE: player_pause(&player, !player.paused); break;
    case MUSIC_SEEK_BACK: case MUSIC_SEEK_FORWARD:
        player_seek(&player, player_position(&player) +
                    (a == MUSIC_SEEK_FORWARD ? 1 : -1) * MUSIC_SEEK_SECONDS * player.rate);
        break;
    case MUSIC_PREV_ALBUM: case MUSIC_NEXT_ALBUM: {
        unsigned i = music_album_step(&library, selected, a == MUSIC_NEXT_ALBUM ? 1 : -1);
        if (i != selected) start(i);
        break;
    }
    case MUSIC_SHUFFLE: shuffle = !shuffle; break;
    default: break;
    }
}

static void draw(size_t offset)
{
    char titles[MUSIC_LIBRARY_ROWS][MUSIC_NAME];
    const char *lines[MUSIC_LIBRARY_ROWS] = {NULL};
    if (view == OPTIONS) {
        screen_music_options(option, shuffle);
    } else if (view == LIBRARY) {
        static unsigned first;
        first = list_first(first, selected, library.count, MUSIC_LIBRARY_ROWS);
        for (unsigned i = 0; i < MUSIC_LIBRARY_ROWS && first + i < library.count; ++i) {
            const char *name = library.tracks[first + i].name;
            // The library only contains .mp3 files. Clip by pixel width in the renderer.
            size_t n = strlen(name) - 4;
            memcpy(titles[i], name, n);
            titles[i][n] = 0;
            lines[i] = titles[i];
        }
        const char *album = library.count ? library.albums[library.tracks[selected].album] : "";
        screen_music_library(lines, first, selected, library.count, *album ? album : "Music", notice);
    } else {
        char title[TITLE_BYTES];
        music_title_window(title, track_title, offset);
        unsigned duration = player.duration > 0 ? (unsigned)(player.duration / player.rate) : 0;
        screen_music_now(title, track_artist, selected, library.count,
                         (unsigned)(player_position(&player) / player.rate),
                         duration, player.paused, shuffle);
    }
}

static int shoulder(unsigned code)
{
    switch (code) {
    case KEY_TAB: return MUSIC_L1;
    case KEY_BACKSPACE: return MUSIC_R1;
    case KEY_PAGEUP: return MUSIC_L2;
    case KEY_PAGEDOWN: return MUSIC_R2;
    default: return -1;
    }
}

static bool dim(int light, int restore)
{
    if (light < 0 || restore <= 0)
        return false;
    char value[16];
    int n = snprintf(value, sizeof value, "%d\n", dark ? restore : 0);
    if (pwrite(light, value, (size_t)n, 0) != n)
        return false;
    dark = !dark;
    if (!dark)
        if (!title_length) {
        strcpy(track_title, "Untitled");
        title_length = strlen(track_title);
    }
    title_started = millis();
    dirty = true;
    return true;
}

static bool input(unsigned code, int value, uint64_t at, int keypad, int light, int level)
{
    int k = shoulder(code);
    if (k >= 0) {
        if (view == PLAYING)
            action(music_press_event(&press[k], map.action[k], value, at));
        return true;
    }
    if (value != 1)
        return true;
    if (code == KEY_RIGHTCTRL) {
        dim(light, level);
        return true;
    }
    if (dark) return true;
    dirty = true;
    if (view == PLAYING) {
        switch (code) {
        case KEY_LEFT: action(MUSIC_PREV_TRACK); break;
        case KEY_RIGHT: action(MUSIC_NEXT_TRACK); break;
        case KEY_LEFTALT: action(MUSIC_PAUSE); break;
        case KEY_LEFTCTRL:
            player_close(&player);
            memset(press, 0, sizeof press);
            view = LIBRARY;
            break;
        }
    } else if (view == OPTIONS) {
        switch (code) {
        case KEY_LEFTCTRL: case KEY_ENTER: view = LIBRARY; break;
        case KEY_UP: case KEY_DOWN: option ^= 1; break;
        case KEY_LEFTALT:
            if (option) music_map_menu(keypad, data, &map);
            else shuffle = !shuffle;
            break;
        }
    } else {
        switch (code) {
        case KEY_LEFTCTRL: return false;
        case KEY_ENTER: option = 0; view = OPTIONS; break;
        case KEY_LEFT: case KEY_RIGHT:
            selected = music_album_step(&library, selected, code == KEY_LEFT ? -1 : 1);
            notice = NULL;
            break;
        case KEY_UP: case KEY_DOWN:
            if (library.count)
                selected = (selected + (code == KEY_UP ? library.count - 1 : 1)) % library.count;
            notice = NULL;
            break;
        case KEY_LEFTALT:
            if (library.count) start(selected);
            break;
        }
    }
    return true;
}

static int run(int keypad, int light, int level)
{
    bool dropped = false;
    uint64_t refresh = 0;
    size_t shown_offset = 0;
    for (;;) {
        uint64_t at = millis();
        if (view == PLAYING) {
            for (unsigned k = 0; k < MUSIC_KEY_COUNT; ++k)
                action(music_press_tick(&press[k], map.action[k], at));
            if (view == PLAYING && !player.paused) {
                int status = player_pump(&player);
                if (status == PLAYER_DONE) {
                    if (shuffle || selected + 1 < library.count)
                        start(next_track(1));
                    else {
                        player_close(&player);
                        view = LIBRARY;
                        dirty = true;
                    }
                } else if (status == PLAYER_ERROR) {
                    player_close(&player);
                    notice = "Audio error";
                    view = LIBRARY;
                    dirty = true;
                }
            }
        }
        bool marquee = !dark && view == PLAYING && title_length > TITLE_CELLS;
        size_t offset = marquee && at >= title_started
            ? music_title_offset(title_length, at - title_started) : 0;
        if (!dark && (dirty || offset != shown_offset ||
                      (view == PLAYING && !player.paused && at >= refresh))) {
            draw(offset);
            shown_offset = offset;
            refresh = at + 1000;
            dirty = false;
        }

        struct pollfd fds[9] = {{.fd = keypad, .events = POLLIN}};
        unsigned nfds = 1;
        int timeout = marquee ? TITLE_STEP_MS : -1;
        if (view == PLAYING && !player.paused) {
            int n = snd_pcm_poll_descriptors_count(player.pcm);
            if (n > 0 && n <= 8 && snd_pcm_poll_descriptors(player.pcm, fds + 1, (unsigned)n) == n)
                nfds += (unsigned)n;
            else timeout = 20;
        }
        for (unsigned k = 0; view == PLAYING && k < MUSIC_KEY_COUNT; ++k) {
            enum music_action hold = map.action[k][MUSIC_HOLD];
            if (press[k].down && (!press[k].held || hold == MUSIC_SEEK_BACK || hold == MUSIC_SEEK_FORWARD)) {
                int ms = press[k].deadline > at ? (int)(press[k].deadline - at) : 0;
                if (timeout < 0 || ms < timeout) timeout = ms;
            }
        }
        if (poll(fds, nfds, timeout) < 0) {
            if (errno == EINTR) continue;
            return 1;
        }
        if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL))
            return 1;
        if (fds[0].revents & POLLIN) {
            struct flip_event ev;
            if (read(keypad, &ev, sizeof ev) != sizeof ev)
                return 1;
            if (ev.type == EV_SYN && ev.code == SYN_DROPPED) {
                dropped = true;
                memset(press, 0, sizeof press);
            } else if (ev.type == EV_SYN && ev.code == SYN_REPORT) {
                dropped = false;
            } else if (!dropped && ev.type == EV_KEY &&
                       !input(ev.code, ev.value, millis(), keypad, light, level)) {
                return 0;
            }
        }
    }
}

int main(void)
{
    screen_set_theme(theme_load());
    int keypad = keypad_open();
    // The launcher records distinct startup failures in the kernel log.
    if (keypad < 0)
        return 10;
    if (!screen_open())
        return 11;
    int level = screen_light(false), light = open(BRIGHTNESS, O_WRONLY | O_CLOEXEC);

    /* Open only device handles needed by the UI before dropping privileges.
     * Music files and their metadata are never decoded as root. */
    const uid_t music_uid = 1001;
    if (setgroups(0, NULL) || setgid(music_uid) || setuid(music_uid) ||
        getuid() != music_uid || geteuid() != music_uid ||
        getgid() != music_uid || getegid() != music_uid ||
        prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0)) {
        screen_close();
        return 12;
    }
    if (setenv("HOME", "/", 1) || mpg123_init() != MPG123_OK) {
        screen_close();
        return 13;
    }
    player.fd = -1;
    random_state = (unsigned)millis();
    data = open(DATA, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    folder = openat(data, "Music", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    music_library_scan(folder, &library);
    music_map_load(data, &map);
    int rc = run(keypad, light, level);
    player_close(&player);
    if (dark) dim(light, level);
    screen_close();
    mpg123_exit();
    return rc;
}
