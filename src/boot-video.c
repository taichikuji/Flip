// Loaded only for Boot to Game. An open fbdev descriptor can precede
// a stuck core or audio init. Wait for SDL to return from presenting video.
#include <SDL/SDL.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>

int SDL_Flip(SDL_Surface *surface)
{
    static int (*present)(SDL_Surface *);
    static unsigned remaining = 2; // Ignore a single initial clear.
    if (!present) present = dlsym(RTLD_NEXT, "SDL_Flip");
    if (!present) return -1;
    int result = present(surface);
    if (!result && remaining && !--remaining) {
        int dir = open(getenv("FLIP_GAME_WORK"), O_DIRECTORY | O_RDONLY | O_CLOEXEC);
        if (dir >= 0) {
            int fd = openat(dir, "game-ready", O_WRONLY | O_CLOEXEC | O_CREAT | O_EXCL, 0600);
            if (fd >= 0) close(fd);
            close(dir);
        }
    }
    return result;
}
