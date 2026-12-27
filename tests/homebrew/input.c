/* Test-only SDL 1.2 ARM layouts. Give the dummy driver V90 dimensions,
 * capture a nonuniform frame and send the central key down and up. */
#include <stdio.h>
#include <dlfcn.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static void *symbol(const char *name)
{
    void *p = dlsym(RTLD_NEXT, name);
    return p ? p : dlsym(dlopen("libSDL-1.2.so.0", RTLD_NOW), name);
}

void *SDL_GetVideoInfo(void)
{
    int *(*info)(void) = symbol("SDL_GetVideoInfo");
    int *i = info();
    if (i) { i[3] = 320; i[4] = 240; }
    return i;
}

int SDL_PollEvent(unsigned char *e)
{
    int (*poll)(void *) = symbol("SDL_PollEvent");
    static unsigned stage;
#ifdef IPK_VM
    static const int first[] = {308, 275, 308, 305}; // open, next page, toggle title, exit
    static const int resume[] = {275, 305};
    const int *keys = access("/run/flip-data/resume", F_OK) ? first : resume;
    unsigned events = keys == first ? 8 : 4;
#else
    static const int keys[] = {305};
    unsigned events = 2;
#endif
    static time_t t;
    if (!t) t = time(NULL);
    if (e && stage < events && time(NULL)-t >= 2+stage) {
        struct surface { unsigned flags; void *fmt; int w,h; unsigned short pitch;
                         unsigned char *pixels; } *(*get)(void) = symbol("SDL_GetVideoSurface");
        struct surface *s = get();
        if (!stage && s && s->pixels && s->w == 320 && s->h == 240) {
            unsigned step = s->pitch / s->w;
            for (int i = step; i < s->pitch * s->h; i += step) {
                if (memcmp(s->pixels+i, s->pixels, step)) {
                    FILE *f = fopen("/frame", "wb");
                    if (!f) break;
                    fwrite(s->pixels, s->pitch, s->h, f);
                    fclose(f);
                    break;
                }
            }
        }
        memset(e, 0, 20);
        e[0] = 2 + stage%2;
        e[2] = 1 - stage%2;
        *(int *)(e+8) = keys[stage/2];
        stage++;
        return 1;
    }
    return poll(e);
}

int SDL_WaitEvent(unsigned char *e)
{
    int (*wait)(void *) = symbol("SDL_WaitEvent");
    return SDL_PollEvent(e) ? 1 : wait(e);
}
