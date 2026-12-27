/* Run the real importer and process supervisor without granting any devices. */
#define WORK "."
#define FLIP_RUN "."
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
    assert(wait_app(pid, display.st_rdev, expected ? message : NULL, sizeof message, mode, -1) == code);
    if (expected) assert(!strcmp(message, expected));
    char byte;
    assert(read(writers[0], &byte, 1) == 0);
    close(writers[0]);
    assert(waitpid(-1, NULL, WNOHANG) == -1 && errno == ECHILD);
}

static void put(const char *path, const char *content)
{
    FILE *f = fopen(path, "w");
    assert(f && fputs(content, f) >= 0 && !fclose(f));
}

static void stamp(const char *session)
{
    FILE *f = fopen(session, "r");
    struct config_proof proof;
    assert(f && config_proof(f, &proof) && !fclose(f));
    f = fopen(CONFIG_WRITTEN, "wb");
    assert(f && fwrite(&proof, sizeof proof, 1, f) == 1 && !fclose(f));
}

static void unchanged(const char *path, const char *expected)
{
    char buf[512];
    FILE *f = fopen(path, "r");
    assert(f && fread(buf, 1, sizeof buf, f) == strlen(expected));
    assert(!memcmp(buf, expected, strlen(expected)) && !fclose(f));
}

static void check_config(void)
{
    assert(!mkdir(DATA, 0700) && !mkdir(DATA "/RetroArch", 0700));
    const char *original = DATA "/RetroArch/retroarch.cfg";
    const char *session = DATA "/RetroArch/.flip-session.cfg";
    const char *before = "audio_volume = \"5\"\nxmb_font = \"\"\nzz_custom = \"keep\"\n";
    put("save-config", "");
    put(original, before);
    put(session, "audio_volume = \"8\"\nxmb_font = \"\"\n");
    assert(!save_game_config()); // Unmarked newline-aligned short write.
    unchanged(original, before);
    stamp(session);
    assert(!save_game_config()); // Even a stamped dump cannot drop old keys.
    unchanged(original, before);
    put(session, before);
    assert(!unlink(CONFIG_WRITTEN) && save_game_config()); // No-op needs no proof.
    const char *with_include = "audio_volume = \"5\"\nzz_custom = \"keep\"\n#include local.cfg\n";
    const char *complete = "audio_volume = \"8\"\nzz_custom = \"keep\"\n#include \"local.cfg\"\n";
    put(original, "#reference \"base.cfg\"\naudio_volume = \"5\"\n");
    put(session, "#reference \"other.cfg\"\naudio_volume = \"8\"\n");
    stamp(session);
    assert(!save_game_config());
    unchanged(original, "#reference \"base.cfg\"\naudio_volume = \"5\"\n");
    const char *ordered = "Mixed = \"y\"\n#include one.cfg\n#include \"two.cfg\"\n";
    put(original, ordered);
    put(session, "audio = \"x\"\nMixed = \"y\"\n#include \"two.cfg\"\n#include \"one.cfg\"\n");
    stamp(session);
    assert(!save_game_config());
    unchanged(original, ordered);
    put(session, "audio = \"x\"\nMixed = \"y\"\n#include \"one.cfg\"\n#include \"two.cfg\"\n");
    stamp(session);
    assert(save_game_config());
    put(original, with_include);
    put(session, "audio_volume = \"8\"\nzz_custom = \"keep\"\n#include \"other.cfg\"\n");
    stamp(session);
    assert(!save_game_config());
    unchanged(original, with_include);
    put(session, complete);
    stamp(session);
    put(session, "audio_volume = \"9\"\nzz_custom = \"keep\"\n#include \"local.cfg\"\n");
    assert(!save_game_config()); // Same-size corruption after close.
    unchanged(original, with_include);
    put(session, "audio_volume = \"8\"\nzz_custom = \"keep\"\ninvalid row\n#include \"local.cfg\"\n");
    stamp(session);
    assert(!save_game_config());
    unchanged(original, with_include);
    put(session, complete);
    stamp(session);
    assert(save_game_config()); // No arbitrary xmb_font sentinel required.
    unchanged(original, complete);
    puts("PASS: unmarked, incomplete, altered include and corrupt configs rejected; complete config saved");
}

int main(int argc, char **argv)
{
    if (argc == 2) ipk_run(open(argv[1], O_RDONLY));
    assert(!prctl(PR_SET_CHILD_SUBREAPER, 1, 0, 0, 0));
    check_config();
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
