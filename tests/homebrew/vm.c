/* Lab kernel has no Miyoo keypad or audio hardware. */
#undef NDEBUG
#include <assert.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>

int keypad_open(void) { return open("/dev/null", O_RDONLY | O_CLOEXEC); }

int __wrap_execve(const char *file, char *const argv[], char *const env[])
{
    assert(getuid() == 1002 && getgid() == 1002 && !getgroups(0, NULL));
    assert(access("/run/flip-data", W_OK) != 0);
    assert(!access("/run/flip-usb.lock", F_OK));
    if (!access("/run/flip-data/disabled", F_OK)) {
        assert(!strcmp(file, "gmu.bin") && argv[1] && !strcmp(argv[1], "-c"));
        assert(access("rock.m3u", F_OK));
        _exit(0);
    }
    if (!strcmp(file, "gmu.bin")) {
        const char *list = "/run/flip-app/.local/share/gmu/playlist.m3u";
        if (!access("/run/flip-data/.flip-gmu-v1", F_OK)) {
            assert(!argv[1] && !access(list, R_OK) && !access("rock.m3u", R_OK));
        } else {
            // Seed one entry before GMU reads and rewrites the playlist.
            assert(argv[1] && !strcmp(argv[1], "-c"));
            assert(!mkdir("/run/flip-app/.local", 0700));
            assert(!mkdir("/run/flip-app/.local/share", 0700));
            assert(!mkdir("/run/flip-app/.local/share/gmu", 0700));
            FILE *f = fopen(list, "w");
            assert(f && fputs("#EXTM3U\n#EXTINF:1,Test\n/mnt/music/Test.mp3\n", f) >= 0 && !fclose(f));
            f = fopen("rock.m3u", "w");
            assert(f && fputs("#EXTM3U\n#EXTINF:1,Test\n/mnt/music/Test.mp3\n", f) >= 0 && !fclose(f));
        }
    }
    char *vars[16] = {"LD_PRELOAD=/input.so", "SDL_VIDEODRIVER=dummy", "SDL_AUDIODRIVER=dummy"};
    int n = 3;
    for (int i = 0; env[i]; ++i)
        if (strncmp(env[i], "SDL_", 4)) vars[n++] = env[i];
    extern char **environ;
    environ = vars;
    return execv(file, argv);
}
