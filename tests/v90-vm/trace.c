/* QEMU-only instrumentation. Link neither into Flip nor into RetroArch. */
#define _GNU_SOURCE
#include <SDL/SDL.h>
#include <dlfcn.h>
#include <stdio.h>
#include <time.h>

static FILE *trace;
static unsigned frame;
static struct { unsigned first, last, key; } events[128];
static unsigned event_count;

__attribute__((constructor))
static void setup(void)
{
    trace = fopen("/mnt/frames.csv", "w");
    if (trace) fputs("frame,guest_monotonic_ns\n", trace);
    FILE *keys = fopen("/mnt/keys.txt", "r");
    if (!keys) return;
    for (; event_count < sizeof(events) / sizeof(*events); ++event_count) {
        if (fscanf(keys, "%u %u %u", &events[event_count].first,
                   &events[event_count].last, &events[event_count].key) != 3) break;
    }
    fclose(keys);
}

int SDL_Flip(SDL_Surface *surface)
{
    static int (*flip)(SDL_Surface *);
    if (!flip) flip = dlsym(RTLD_NEXT, "SDL_Flip");
    if (!flip) return -1;
    int rc = flip(surface);
    struct timespec ts;
    ++frame;
    if (trace && !clock_gettime(CLOCK_MONOTONIC, &ts))
        fprintf(trace, "%u,%lld\n", frame, (long long)ts.tv_sec * 1000000000 + ts.tv_nsec);
    return rc;
}

Uint8 *SDL_GetKeyState(int *count)
{
    static Uint8 keys[SDLK_LAST];
    for (unsigned i = 0; i < SDLK_LAST; ++i) keys[i] = 0;
    for (unsigned i = 0; i < event_count; ++i)
        if (events[i].key < SDLK_LAST && frame >= events[i].first && frame <= events[i].last)
            keys[events[i].key] = SDL_PRESSED;
    if (count) *count = SDLK_LAST;
    return keys;
}
