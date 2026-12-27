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

static void check_ipk_state(void)
{
    // A package with the right length but different bytes stays ephemeral.
    put("similar.ipk", "");
    assert(!truncate("similar.ipk", gmu.size));
    int archive = open("similar.ipk", O_RDONLY);
    assert(archive >= 0 && select_state(archive) && !persistent);
    put(gmu.marker, "");
#ifndef __arm__
    // User-mode QEMU can't exec the system BusyBox applet. The VM tests it.
    assert(select_state(archive) && !persistent);
#endif
    close(archive);
    assert(!unlink(gmu.marker));
    put(MOUNTED, "");
    put(MTP, "");
    assert(!lock_data() && !unlink(MTP));
    assert(lock_data() && !lock_data() && !rmdir(USB_LOCK));

    const char *book = READER_BOOKS "0123456789abcdef0123456789abcdef.address";
    const char *address = "address=0000000000000078\n";
    assert(!mkdir("mnt", 0700) && !mkdir("mnt/apps", 0700) && !mkdir("mnt/apps/reader", 0700));
    assert(!mkdir(READER_DIR, 0700) && !mkdir(READER_BOOKS, 0700));
    put(book, address);
    put(READER_DIR "settings", "show_title_bar=false\n");
    put(READER_BOOKS "tmp.cache", "cache");
    put(READER_DIR "reader", "not a setting");
    assert(save_state(&reader));
    assert(!unlink(book) && !unlink(READER_DIR "settings"));
    assert(!unlink(READER_BOOKS "tmp.cache") && !unlink(READER_DIR "reader"));
    assert(!rmdir(READER_BOOKS) && !rmdir(READER_DIR));
    assert(restore_state(&reader));
    unchanged(book, address);
    unchanged(READER_DIR "settings", "show_title_bar=false\n");
    assert(access(READER_BOOKS "tmp.cache", F_OK) && access(READER_DIR "reader", F_OK));
    for (unsigned i = 0; i < BOOK_LIMIT; ++i) {
        char file[128];
        snprintf(file, sizeof file, READER_BOOKS "%032x.address", i);
        put(file, address);
    }
    assert(!save_state(&reader));
    for (unsigned i = 0; i < BOOK_LIMIT; ++i) {
        char file[128];
        snprintf(file, sizeof file, READER_BOOKS "%032x.address", i);
        assert(!unlink(file));
    }
    assert(!chmod(book, 0700) && !save_state(&reader) && !chmod(book, 0600));
    put(book, "address=1\n");
    assert(!save_state(&reader));
    assert(!unlink(book) && !symlink("/dev/zero", book));
    assert(!save_state(&reader));
    assert(!unlink(book) && !unlink(READER_DIR "settings"));
    assert(!rmdir(READER_BOOKS) && !rmdir(READER_DIR));
    assert(restore_state(&reader));
    unchanged(book, address);
    assert(!mkdir(".config", 0700) && !mkdir(".config/gmu", 0700));
    assert(!mkdir(".local", 0700) && !mkdir(".local/share", 0700) && !mkdir(".local/share/gmu", 0700));
    assert(!mkdir(GMU_DIR, 0700));
    put(GMU_CONF, "Gmu.Volume=10\n");
    put(GMU_LIST, "#EXTM3U\n#EXTINF:1,Test\n/mnt/music/a.mp3\n");
    assert(save_state(&gmu));
    put(GMU_CONF, "Gmu.Volume=12\n");
    interrupted = SIGTERM;
    assert(!save_state(&gmu));
    interrupted = 0;
    struct rlimit old;
    assert(!getrlimit(RLIMIT_FSIZE, &old));
    struct rlimit limit = {8, old.rlim_max};
    assert(signal(SIGXFSZ, SIG_IGN) != SIG_ERR);
    assert(!setrlimit(RLIMIT_FSIZE, &limit));
    assert(!save_state(&gmu)); // short temporary write or buffered flush
    assert(!setrlimit(RLIMIT_FSIZE, &old));
    assert(!rename(".local", "old-local") && !symlink("old-local", ".local"));
    assert(!save_state(&gmu));
    assert(!unlink(".local") && !rename("old-local", ".local"));
    assert(!truncate(GMU_LIST, STATE_LIMIT + 1));
    assert(!save_state(&gmu));
    put(GMU_LIST, "#EXTM3U\npartial");
    assert(!save_state(&gmu));
    assert(!unlink(GMU_LIST) && !unlink(GMU_CONF));
    assert(restore_state(&gmu));
    unchanged(GMU_CONF, "Gmu.Volume=10\n");
    unchanged(GMU_LIST, "#EXTM3U\n#EXTINF:1,Test\n/mnt/music/a.mp3\n");
    put(GMU_CONF, "Gmu.Volume=11\n");
    assert(save_state(&gmu));
    assert(!unlink(GMU_CONF) && !unlink(GMU_LIST));
    assert(restore_state(&gmu));
    unchanged(GMU_CONF, "Gmu.Volume=11\n");
    assert(!unlink(GMU_CONF) && !unlink(GMU_LIST));
    assert(!truncate(gmu.path, 7));
    assert(!restore_state(&gmu));
    unchanged(book, address);
    puts("PASS: isolated IPK settings, playlist, addresses, limits and recovery");
}

int main(int argc, char **argv)
{
    if (argc == 2) {
        char link[IPK_LINK] = "";
        ipk_unpack(open(argv[1], O_RDONLY), link);
        ipk_run(link, false);
    }
    assert(!prctl(PR_SET_CHILD_SUBREAPER, 1, 0, 0, 0));
    check_config();
    check_ipk_state();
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
