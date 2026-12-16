/* QEMU-only. Exercise the real st-sdl keyboard by selecting i and d.
 * Type a shifted character and erase it before running the command. */
#include <SDL/SDL.h>
#include <dlfcn.h>

int SDL_WaitEvent(SDL_Event *event)
{
    static const int keys[] = {
        SDLK_DOWN, SDLK_DOWN,
        SDLK_RIGHT, SDLK_RIGHT, SDLK_RIGHT, SDLK_RIGHT,
        SDLK_RIGHT, SDLK_RIGHT, SDLK_RIGHT, SDLK_RIGHT,
        SDLK_TAB, SDLK_LALT, -SDLK_TAB, SDLK_BACKSPACE, SDLK_LALT,
        SDLK_DOWN, SDLK_LEFT, SDLK_LEFT, SDLK_LEFT, SDLK_LEFT, SDLK_LEFT,
        SDLK_LALT, SDLK_RETURN, SDLK_RCTRL,
    };
    static unsigned i;
    int (*poll)(SDL_Event *) = dlsym(RTLD_NEXT, "SDL_PollEvent");
    if (poll(event)) return 1;
    SDL_Delay(i + 1 == sizeof keys / sizeof *keys ? 800 : 50);
    if (poll(event)) return 1;
    if (i == sizeof keys / sizeof *keys) return 0;
    int key = keys[i++];
    *event = (SDL_Event){.key = {
        .type = key < 0 ? SDL_KEYUP : SDL_KEYDOWN,
        .state = key < 0 ? SDL_RELEASED : SDL_PRESSED,
        .keysym.sym = key < 0 ? -key : key,
    }};
    return 1;
}
