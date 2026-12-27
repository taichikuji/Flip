/* ARM user-mode only. Intercept the two exec boundaries to substitute QEMU
 * and SDL dummy for the physical supervisor and framebuffer. */
#include "apps.h"
#include "ipk.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <unistd.h>
#undef NDEBUG
#include <assert.h>

int __wrap_execve(const char *file, char *const argv[], char *const env[])
{
    if (!strcmp(file, "/bin/flip-helper")) {
        assert(!chdir("/run/flip-app"));
        assert(!prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0));
        char link[IPK_LINK] = "";
        ipk_unpack(3, link);
        ipk_run(link, false);
    }
    assert(getuid() == 1002 && getgid() == 1002);
    char *args[32] = {"/qemu-arm", "-cpu", "arm926", "-E", "SDL_VIDEODRIVER=dummy",
                     "-E", "SDL_AUDIODRIVER=dummy", "-E", "LD_PRELOAD=/input.so"};
    for (int i = 0; argv[i]; ++i) args[9+i] = argv[i];
    extern char **environ; environ = (char **)env;
    return execv(args[0],args);
}
int main(void)
{
    struct app_entry apps[APP_LIMIT];
    int fd = open(APP_DIR, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    assert(apps_scan(fd, apps) == 1 && apps->ipk);
    char out[APP_DETAIL];
    int result = app_run(fd, apps, out);
    fprintf(stderr,"%d %s\n", result, out);
    return result;
}
