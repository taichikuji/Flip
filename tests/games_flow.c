/* Replace physical input and screen output, leaving the launcher's exec real. */
#include "keypad.h"
#include "screen.h"
#include "explorer.h"
#undef NDEBUG
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <unistd.h>

int keypad_open(void)
{
    FILE *f = fopen("opens", "r");
    const char *keys = getenv(f ? "RETURN_KEYS" : "FIRST_KEYS");
    if (f) {
        fclose(f);
        // Serial getty must be adopted by init, not by the resumed launcher.
        int subreaper = -1;
        assert(!prctl(PR_GET_CHILD_SUBREAPER, &subreaper, 0, 0, 0));
        assert(subreaper == 0);
    }
    f = fopen("opens", "a");
    assert(f && fprintf(f, "%ld\n", (long)getpid()) > 0 && !fclose(f));
    int fd[2];
    assert(!pipe(fd) && !fcntl(fd[0], F_SETFD, FD_CLOEXEC));
    for (; keys && *keys; ++keys) {
        struct flip_event ev = {.type = EV_KEY, .value = 1,
            .code = *keys == 'D' ? KEY_DOWN : *keys == 'L' ? KEY_LEFT :
                    *keys == 'A' ? KEY_LEFTALT : KEY_LEFTCTRL};
        assert(write(fd[1], &ev, sizeof ev) == sizeof ev);
    }
    close(fd[1]);
    return fd[0];
}

bool __wrap_screen_open(void) { return true; }
void __wrap_screen_close(void) {}
void __wrap_screen_files(const struct file_view *v)
{
    assert(v->games);
    if (v->home) {
        printf("home: %s\n", v->rows[v->selected].name);
        fflush(stdout);
        return;
    }
    printf("%s: %s (%s)\n", v->folder, v->count ? v->rows[v->selected].name : "-", v->notice ? v->notice : "-");
    fflush(stdout);
}
bool __wrap_screen_launcher(unsigned tile, bool opened, int charge, bool charging, bool data_refused)
{
    (void)opened; (void)charge; (void)charging;
    if (data_refused) puts("data setup refused");
    printf("tile %u\n", tile);
    return true;
}
