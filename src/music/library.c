#define _DEFAULT_SOURCE
#include "library.h"

#include <dirent.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static int cmp_album(const void *a, const void *b) { return strcasecmp(a, b); }
static int cmp_track(const void *a, const void *b)
{
    const struct music_track *left = a, *right = b;
    if (left->album != right->album)
        return left->album < right->album ? -1 : 1;
    return cmp_album(left->name, right->name);
}

static void collect(int folder, struct music_library *l, unsigned album, int dirs)
{
    int fd = openat(folder, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0)
        return;
    DIR *dir = fdopendir(fd);
    if (!dir) {
        close(fd);
        return;
    }
    for (struct dirent *e; (e = readdir(dir));) {
        if (e->d_name[0] == '.' || strlen(e->d_name) >= MUSIC_NAME)
            continue;
        // Use the type from readdir when available. Playback still opens
        // with O_NOFOLLOW and checks the actual file before decoding.
        unsigned type = e->d_type;
        if (type == DT_UNKNOWN) {
            struct stat st;
            if (fstatat(folder, e->d_name, &st, AT_SYMLINK_NOFOLLOW))
                continue;
            type = IFTODT(st.st_mode);
        }
        if (dirs && type == DT_DIR && l->album_count < ALBUM_LIMIT) {
            strcpy(l->albums[l->album_count++], e->d_name);
        } else if (type == DT_REG) {
            size_t len = strlen(e->d_name);
            if (len <= 4 || strcasecmp(e->d_name + len - 4, ".mp3"))
                continue;
            struct music_track *t = &l->tracks[l->count++];
            t->album = album;
            strcpy(t->name, e->d_name);
            if (l->count == TRACK_LIMIT)
                break;
        }
    }
    closedir(dir);
}

void music_library_scan(int folder, struct music_library *l)
{
    l->album_count = 1; /* Tracks directly in Music are a single unnamed album. */
    l->count = 0;
    l->albums[0][0] = 0;
    collect(folder, l, 0, 1);
    qsort(l->albums + 1, l->album_count - 1, sizeof l->albums[0], cmp_album);
    for (unsigned i = 1; i < l->album_count && l->count < TRACK_LIMIT; ++i) {
        int fd = openat(folder, l->albums[i], O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (fd >= 0) {
            collect(fd, l, i, 0);
            close(fd);
        }
    }
    qsort(l->tracks, l->count, sizeof l->tracks[0], cmp_track);
}

unsigned music_album_step(const struct music_library *l, unsigned track, int direction)
{
    if (track >= l->count)
        return track;
    unsigned current = l->tracks[track].album;
    unsigned i = track;
    for (unsigned n = 0; n < l->count; ++n) {
        i = (i + (direction > 0 ? 1 : l->count - 1)) % l->count;
        if (l->tracks[i].album != current) {
            while (i && l->tracks[i - 1].album == l->tracks[i].album) --i;
            return i;
        }
    }
    return track;
}
