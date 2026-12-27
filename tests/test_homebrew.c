/* Run the real importer and process supervisor without granting any devices. */
#define WORK "."
#define main device_main
#include "../src/homebrew.c"
#undef main
#undef NDEBUG
#include <assert.h>

static void check_exit(enum launch_mode mode, bool crash, int code, const char *expected)
{
    struct stat display;
    assert(!stat("/dev/zero", &display));
    int writers[2];
    assert(pipe2(writers, O_NONBLOCK) == 0);
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        close(writers[0]);
        assert(open("/dev/zero", O_RDONLY) >= 0);
        if (!crash) _exit(0);
        int ready[2];
        assert(!pipe(ready));
        pid_t orphan = fork();
        assert(orphan >= 0);
        if (!orphan) {
            assert(setsid() >= 0);
            assert(write(ready[1], "!", 1) == 1);
            sleep(20);
            _exit(1);
        }
        char byte;
        assert(read(ready[0], &byte, 1) == 1);
        raise(SIGKILL);
    }
    close(writers[1]);
    if (!crash) {
        // Force exit before the first display poll, leaving wait_app to reap.
        siginfo_t info;
        assert(!waitid(P_PID, pid, &info, WEXITED | WNOWAIT));
    }
    char message[64] = "";
    assert(wait_app(pid, display.st_rdev, expected ? message : NULL, sizeof message, mode) == code);
    if (expected) assert(!strcmp(message, expected));
    char byte;
    assert(read(writers[0], &byte, 1) == 0);
    close(writers[0]);
    assert(waitpid(-1, NULL, WNOHANG) == -1 && errno == ECHILD);
}

int main(int argc, char **argv)
{
    if (argc == 2) ipk_run(open(argv[1], O_RDONLY));
    assert(!prctl(PR_SET_CHILD_SUBREAPER, 1, 0, 0, 0));
    check_exit(NORMAL_APP, true, 1, "RETROARCH STOPPED: SIGNAL 9");
    check_exit(NORMAL_APP, false, 0, "");
    check_exit(MANUAL_GAME, false, 1, "RETROARCH DID NOT OPEN DISPLAY");
    check_exit(MANUAL_GAME, false, 1, NULL);
    check_exit(BOOT_GAME, false, 1, "RETROARCH DID NOT PRESENT VIDEO");
    assert(!close(open("game-ready", O_CREAT | O_EXCL | O_WRONLY, 0600)));
    check_exit(BOOT_GAME, false, 0, "");
    assert(!unlink("game-ready"));
    puts("PASS: quick app, manual and boot exits, crashed app and detached writer reaped");
}
