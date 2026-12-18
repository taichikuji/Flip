/* QEMU only. Press A and double-tap R1. Only a later SDL quit may stop the game. */
#include <SDL/SDL.h>
#include <stdio.h>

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


int SDL_PeepEvents(SDL_Event *events, int count, SDL_eventaction action, Uint32 mask)
{
    static int sent;
    if (count < 1 || action != SDL_GETEVENT || mask != SDL_QUITMASK || polls < 140 || sent)
        return 0;
    events[0].type = SDL_QUIT;
    sent = 1;
    fputs("FLIP TEST: survived double R1\n", stderr);
    return 1;
}
