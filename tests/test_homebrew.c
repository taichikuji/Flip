/* Run the real importer and process supervisor without granting any devices. */
#define main device_main
#include "../src/homebrew.c"
#undef main
#include <assert.h>

static void check_exit(bool crash)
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
    char message[64] = "";
    assert(wait_app(pid, display.st_rdev, message, sizeof message, false) == (int)crash);
    assert(!strcmp(message, crash ? "RETROARCH STOPPED: SIGNAL 9" : ""));
    char byte;
    assert(read(writers[0], &byte, 1) == 0);
    close(writers[0]);
    assert(waitpid(-1, NULL, WNOHANG) == -1 && errno == ECHILD);
}

int main(int argc, char **argv)
{
    if (argc == 2) ipk_run(open(argv[1], O_RDONLY));
    assert(!prctl(PR_SET_CHILD_SUBREAPER, 1, 0, 0, 0));
    check_exit(true);
    check_exit(false);
    puts("PASS: crashed app and detached writer reaped before next app");
}
