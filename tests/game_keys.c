/* QEMU only. Press A, then two R1 presses separated by a release, without a frame limit. */
#include <SDL/SDL.h>

static int polls;

void SDL_PumpEvents(void)
{
    ++polls;
}

Uint8 *SDL_GetKeyState(int *count)
{
    static Uint8 keys[SDLK_LAST];
    if (count) *count = SDLK_LAST;
    keys[SDLK_LALT] = polls >= 10 && polls <= 20;
    keys[SDLK_BACKSPACE] = polls == 30 || polls == 36;
    return keys;
}
