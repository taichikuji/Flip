/* Replace physical devices only. Feed each reopened evdev handle a fresh queue. */
#include "keypad.h"
#include "screen.h"
#include "explorer.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <assert.h>

int keypad_open(void)
{
    static unsigned opens;
    int fd[2];
    assert(!pipe(fd));
    const char *keys = getenv(opens++ ? "RETURN_KEYS" : "FIRST_KEYS");
    for (; keys && *keys; ++keys) {
        struct flip_event ev = {.type=EV_KEY, .value=1,
            .code=*keys == 'D' ? KEY_DOWN : *keys == 'L' ? KEY_LEFT : *keys == 'A' ? KEY_LEFTALT : KEY_LEFTCTRL};
        assert(write(fd[1], &ev, sizeof ev) == sizeof ev);
    }
    close(fd[1]);
    return fd[0];
}
bool __wrap_screen_open(void) { return true; }
void __wrap_screen_close(void) {}
void __wrap_screen_files(const struct file_view *v) { assert(v->games); }
bool __wrap_screen_launcher(unsigned tile, bool opened, int charge, bool charging)
{
    printf("tile %u\n", tile);
    return true;
}
void __wrap_screen_apps(const struct app_entry *a, size_t count, size_t selected,
                        enum apps_view view, unsigned action, unsigned scroll,
                        int charge, bool charging, const char *status, const char *detail)
{
    printf("error %s\n", detail);
}
