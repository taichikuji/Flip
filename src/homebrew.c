#include "ipk.h"
#include "keypad.h"
#include "game-files.h"
#include "config-proof.h"
#include "app-profile.h"
#include "cpu-clock-rates.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <linux/vt.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#ifndef WORK
#define WORK FLIP_RUN "/flip-app"
#endif
#ifndef GAME_SCRIPT
#define GAME_SCRIPT "/etc/flip-game"
#endif
#define GAME_ERROR WORK "/game-error"
enum { APP_ID = 1002, ARCHIVE = 3 };
static volatile sig_atomic_t interrupted;

#include "ipk-state.h"

static void stop(int sig)
{
    interrupted = sig;
}

static bool has_display(pid_t pid, dev_t display)
{
    char path[64];
    snprintf(path, sizeof path, "/proc/%d/fd", pid);
    DIR *fds = opendir(path);
    if (!fds) return false;
    bool found = false;
    for (struct dirent *e; (e = readdir(fds));) {
        struct stat st;
        if (*e->d_name != '.' && !fstatat(dirfd(fds), e->d_name, &st, 0) &&
            S_ISCHR(st.st_mode) && st.st_rdev == display) {
            found = true;
            break;
        }
    }
    closedir(fds);
    return found;
}

// The board lacks /proc/.../children. As a dedicated subreaper we can
// identify adopted children by PPid even if they started another session.
static void reap(void)
{
    while (true) {
        pid_t child = waitpid(-1, NULL, WNOHANG);
        if (child < 0 && errno == ECHILD) return;
        if (child != 0) continue;
        DIR *proc = opendir("/proc");
        if (!proc) { perror("/proc"); return; }
        for (struct dirent *e; (e = readdir(proc));) {
            int pid = atoi(e->d_name);
            if (pid <= 0) continue;
            char path[64], line[512];
            snprintf(path, sizeof path, "/proc/%d/stat", pid);
            int fd = open(path, O_RDONLY);
            if (fd < 0) continue;
            ssize_t n = read(fd, line, sizeof line - 1);
            close(fd);
            if (n <= 0) continue;
            line[n] = 0;
            char *end = strrchr(line, ')');
            int parent;
            if (end && sscanf(end, ") %*c %d", &parent) == 1 && parent == getpid())
                kill(pid, SIGKILL);
        }
        closedir(proc);
        usleep(10000);
    }
}

enum launch_mode { NORMAL_APP, MANUAL_GAME, BOOT_GAME };

static int wait_app(pid_t pid, dev_t display, char *message, size_t cap, enum launch_mode mode, int handoff)
{
    bool boot = mode == BOOT_GAME;
    int status = 0, ticks = 0;
    const char *failure = boot ? "RETROARCH DID NOT PRESENT VIDEO" : "RETROARCH DID NOT OPEN DISPLAY";
    bool started = false, exited = false;
    while (!interrupted) {
        pid_t result = waitpid(pid, &status, started ? 0 : WNOHANG);
        // The last presentation and a clean exit may share a polling interval.
        if (boot && !started) started = !access(WORK "/game-ready", F_OK);
        if (result == pid) { exited = true; break; }
        if (result < 0 && errno != EINTR) break;
        if (started || (!boot && has_display(pid, display))) {
            started = true;
        } else if (++ticks > 120) {
            // The child holds this CLOEXEC pipe open until the game script starts.
            struct pollfd pipe = {.fd = handoff};
            if (boot && poll(&pipe, 1, 0) == 0) failure = "GAME SCRIPT DID NOT START";
            else if (boot && !has_display(pid, display)) failure = "RETROARCH DID NOT OPEN DISPLAY";
            if (message) snprintf(message, cap, "%s", failure);
            else fprintf(stderr, "No /dev/fb0 within 12s. Apps cannot use /dev/mem.\n");
            break;
        } else usleep(100000);
    }
    if (!exited) kill(pid, SIGKILL);
    reap();
    if (!exited) return 1;
    if (WIFEXITED(status)) {
        int code = WEXITSTATUS(status);
        if (mode != NORMAL_APP && !code && !started) {
            if (message) snprintf(message, cap, "%s", failure);
            return 1;
        }
        if (code && message) snprintf(message, cap, "RETROARCH EXIT CODE %d", code);
        return code;
    }
    if (WIFSIGNALED(status)) {
        int sig = WTERMSIG(status);
        fprintf(stderr, "App stopped by signal %d\n", sig);
        // SIGKILL alone does not distinguish an OOM kill from other causes.
        if (message) snprintf(message, cap, "RETROARCH STOPPED: SIGNAL %d", sig);
    }
    return 1;
}

static int compare_keys(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

// The pinned writer emits canonical quoted assignments, references and includes.
static bool valid_record(char *line)
{
    char *value;
    if (!strncmp(line, "#include \"", 10)) value = line + 10;
    else if (!strncmp(line, "#reference \"", 12)) value = line + 12;
    else {
        char *end = line + strcspn(line, " \t\r\n#=");
        if (end == line || strncmp(end, " = \"", 4)) return false;
        for (char *key = line; key < end; ++key)
            if (iscntrl((unsigned char)*key)) return false;
        *end = 0;
        value = end + 4;
    }
    while (*value && *value != '"' && !iscntrl((unsigned char)*value)) ++value;
    return !strcmp(value, "\"\n");
}

// The frontend groups references first and includes last. Preserve each list in order.
static int next_path(FILE *f, char line[4096], const char *prefix)
{
    size_t len = strlen(prefix);
    while (fgets(line, 4096, f)) {
        if (strncmp(line, prefix, len)) continue;
        char *path = line + len;
        while (isspace((unsigned char)*path)) ++path;
        char *end;
        if (*path == '"') {
            end = strchr(++path, '"');
            if (!end) return -1;
        } else end = path + strcspn(path, " \t\r\n");
        if (end == path) return -1;
        *end = 0;
        memmove(line, path, strlen(path) + 1);
        return 1;
    }
    return ferror(f) ? -1 : 0;
}

static bool same_paths(FILE *old, FILE *next, const char *prefix)
{
    char a[4096], b[4096];
    if (fseek(old, 0, SEEK_SET) || fseek(next, 0, SEEK_SET)) return false;
    for (;;) {
        int before = next_path(old, a, prefix), after = next_path(next, b, prefix);
        if (before != after || before < 0) return false;
        if (!before) return true;
        if (strcmp(a, b)) return false;
    }
}

// The pointer table grows up and the names grow down in one bounded allocation.
static bool valid_config_dump(FILE *old, FILE *next, char **keys, size_t space)
{
    char line[4096];
    size_t count = 0;
    bool sorted = true, directives = false;
    if (fseek(old, 0, SEEK_SET) || fseek(next, 0, SEEK_SET)) return false;
    while (fgets(line, sizeof line, next)) {
        if (!valid_record(line)) return false;
        if (*line == '#') { directives = true; continue; }
        size_t len = strlen(line) + 1;
        if ((count + 1) * sizeof *keys + len > space) return false;
        space -= len;
        keys[count] = memcpy((char *)keys + space, line, len);
        if (count && strcmp(keys[count - 1], line) > 0) sorted = false;
        ++count;
    }
    if (ferror(next) || !count) return false;
    // RetroArch sorts case-insensitively. Mixed-case custom keys may need sorting.
    if (!sorted) qsort(keys, count, sizeof *keys, compare_keys);
    while (fgets(line, sizeof line, old)) {
        if (!strchr(line, '\n') && !feof(old)) return false;
        char *key = line;
        while (isspace((unsigned char)*key)) ++key;
        if (!*key) continue;
        if (*key == '#') { directives = true; continue; }
        key[strcspn(key, " \t\r\n=")] = 0;
        if (!bsearch(&key, keys, count, sizeof *keys, compare_keys)) return false;
    }
    return !ferror(old) && (!directives ||
        (same_paths(old, next, "#include ") && same_paths(old, next, "#reference ")));
}

// Only unadjusted sessions request a commit. The child has exited, its
// descendants are reaped and the USB lock still excludes other DATA writers.
static bool save_game_config(void)
{
    if (access(WORK "/save-config", F_OK)) return errno == ENOENT;
    const char *path = DATA "/RetroArch/retroarch.cfg";
    const char *session = DATA "/RetroArch/.flip-session.cfg";
    FILE *old = read_file(path), *next = read_file(session);
    struct config_proof before, after, written;
    bool ok = old && next && config_proof(old, &before) && config_proof(next, &after);
    bool same = ok && same_proof(before, after);
    if (ok && !same) {
        FILE *mark = read_file(WORK "/" CONFIG_WRITTEN);
        ok = mark && fread(&written, sizeof written, 1, mark) == 1 &&
             fgetc(mark) == EOF && !ferror(mark) && same_proof(written, after);
        if (mark && fclose(mark)) ok = false;
        // On ARM the separator, quotes and newline cover each pointer and NUL.
        uint64_t bound = after.bytes * (sizeof(char *) > 4 ? 2 : 1);
        size_t space = bound < 256 * 1024 ? bound : 256 * 1024;
        char **keys = ok ? malloc(space) : NULL;
        ok = keys && valid_config_dump(old, next, keys, space);
        free(keys);
    }
    if (old && fclose(old)) ok = false;
    if (next && fclose(next)) ok = false;
    if (!ok || same) return ok;

    int dir = open(DATA "/RetroArch", O_DIRECTORY | O_RDONLY | O_CLOEXEC);
    if (dir < 0) return false;
    ok = !rename(session, path) && !fsync(dir);
    close(dir);
    return ok;
}

static int supervise(dev_t display, struct app_profile *console_app, char *const game[],
                     char *message, size_t cap)
{
    enum launch_mode mode = !game ? NORMAL_APP : game[5] ? BOOT_GAME : MANUAL_GAME;
    int ready[2];
    if (prctl(PR_SET_CHILD_SUBREAPER, 1, 0, 0, 0) || pipe2(ready, O_CLOEXEC)) {
        perror("App supervision");
        return 1;
    }
    pid_t pid = fork();
    if (!pid) {
        close(ready[0]);
        struct rlimit processes = {32, 32};
        // Only the system game runner needs DATA write access. Keep the
        // normal app group for the temporary device grants.
        gid_t data = 1001;
        if (setrlimit(RLIMIT_NPROC, &processes) ||
            setgroups(game ? 1 : 0, &data) || setgid(APP_ID) || setuid(APP_ID) ||
            getuid() != APP_ID || getgid() != APP_ID ||
            prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) || chdir(WORK)) {
            perror("Cannot isolate app");
            _exit(1);
        }
        if (game) {
            char *args[] = {GAME_SCRIPT, game[0], game[1], game[2], game[3], NULL};
            char *env[] = {"PATH=/bin:/usr/bin", "HOME=" FLIP_RUN "/flip-data/RetroArch", "FLIP_GAME_WORK=" WORK,
                           "SDL_VIDEODRIVER=fbcon", "SDL_FBDEV=/dev/fb0", "SDL_NOMOUSE=1",
                           "LD_LIBRARY_PATH=/usr/lib/flip-miyoo",
                           mode == BOOT_GAME ? "FLIP_AUTOSTART=1" : NULL, NULL};
            execve(args[0], args, env);
            perror("Games");
            _exit(1);
        }
        if (console_app) {
            char *args[APP_PROFILE_ARGS + 2] = {console_app->target};
            for (unsigned i = 0; i < console_app->nargs; ++i) args[i + 1] = console_app->arg[i];
            const char *cwd = app_profile_cwd(console_app);
            if (cwd && chdir(cwd)) { perror("App working directory"); _exit(1); }
            char *env[] = {"PATH=/bin:/usr/bin", "HOME=" WORK, "SHELL=/bin/sh",
                           "SDL_VIDEODRIVER=fbcon", "SDL_FBDEV=/dev/fb0", "SDL_NOMOUSE=1",
                           "LD_LIBRARY_PATH=/usr/lib/flip-miyoo", NULL};
            execve(args[0], args, env);
            perror("Console app");
            _exit(1);
        }
        char link[IPK_LINK] = "";
        ipk_unpack(ARCHIVE, link);
        if (persistent && !restore_state(persistent)) {
            fputs("Cannot restore app data. Remove the .persist marker to run without it.\n", stderr);
            _exit(1);
        }
        ipk_run(link, persistent == &gmu && !access(GMU_CONF, F_OK));
    }
    close(ready[1]);
    if (!console_app && !game) close(ARCHIVE);
    if (pid < 0) {
        perror("Cannot start app");
        close(ready[0]);
        return 1;
    }
    // Boot must cover a stalled exec too. Keep import time outside the manual deadline.
    if (mode != BOOT_GAME) {
        char byte;
        while (!interrupted && read(ready[0], &byte, 1) < 0 && errno == EINTR) {}
    }
    int result = wait_app(pid, display, message, cap, mode, ready[0]);
    close(ready[0]);
    return result;
}

static bool set_cpu_clock(unsigned int mhz)
{
    int fd = open(FLIP_CPU_CLOCK_RATE, O_WRONLY | O_CLOEXEC);
    if (fd < 0) return false;
    char value[12];
    int size = snprintf(value, sizeof value, "%u\n", mhz);
    ssize_t written = write(fd, value, size);
    int failure = written < 0 ? errno : EIO;
    close(fd);
    if (written == size) return true;
    errno = failure;
    return false;
}

static bool restore_cpu_clock(void)
{
    if (set_cpu_clock(0)) return true;
    usleep(10000);
    if (set_cpu_clock(0)) return true;
    perror("Cannot restore CPU clock");
    return false;
}

// A supervised app must not cancel an active game's lease.
static bool restore_before_app(bool locked)
{
    if (access(FLIP_CPU_CLOCK_RATE, F_OK) && errno == ENOENT) return true;
    if (!locked && mkdir(USB_LOCK, 0700)) {
        fputs("DATA BUSY; TRY AGAIN\n", stderr);
        return false;
    }
    bool ok = restore_cpu_clock();
    if (!locked) rmdir(USB_LOCK);
    if (!ok) fputs("CPU CLOCK NOT RESTORED; RESTART\n", stderr);
    return ok;
}

static int devices(struct app_profile *console_app, char *const game[], unsigned int mhz,
                   char *message, size_t cap)
{
    char keypad[64];
    const char *nodes[] = {"/dev/fb0", keypad, "/dev/tty0",
        "/dev/tty1", "/dev/snd/controlC0", "/dev/snd/pcmC0D0p", "/dev/snd/timer"};
    enum { COUNT = sizeof nodes / sizeof *nodes };
    struct stat saved[COUNT] = {0};
    struct sigaction action = {.sa_handler = stop};
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGHUP, &action, NULL);
    sigaction(SIGINT, &action, NULL);
    if ((mkdir(WORK, 0700) && errno != EEXIST) ||
        mount("tmpfs", WORK, "tmpfs", MS_NOSUID | MS_NODEV,
              "size=8m,nr_inodes=640,mode=0700,uid=1002,gid=1002")) {
        perror("Cannot prepare app tmpfs");
        return 1;
    }
    int result = 1, keyboard = -1;
    const char *clock_error = NULL;
    struct termios console;
    struct fb_var_screeninfo mode;
    int keys = keypad_open();
    int fb = open(nodes[0], O_RDWR | O_CLOEXEC);
    if (fb < 0 || ioctl(fb, FBIOGET_VSCREENINFO, &mode)) {
        perror("/dev/fb0");
        goto done;
    }
    if (keys < 0) {
        fprintf(stderr, "Missing miyoo_keypad input device\n");
        goto done;
    }
    snprintf(keypad, sizeof keypad, "/proc/self/fd/%d", keys);
    if (tcgetattr(0, &console) || ioctl(0, KDGKBMODE, &keyboard)) {
        perror("/dev/tty1");
        goto done;
    }
    // Console-only packages do not get playback devices.
    for (int i = 0; i < (console_app ? 4 : COUNT); i++) {
        struct stat st;
        if (stat(nodes[i], &st) || !S_ISCHR(st.st_mode)) {
            if (i == COUNT - 1) continue; // Optional ALSA timer.
            fprintf(stderr, "Missing device %s\n", nodes[i]);
            if (message) snprintf(message, cap, "MISSING DEVICE %s", nodes[i]);
            goto done;
        }
        saved[i] = st;
        if (chown(nodes[i], -1, APP_ID) || chmod(nodes[i], st.st_mode | (nodes[i] == keypad ? 0040 : 0060))) {
            perror(nodes[i]);
            goto done;
        }
    }
    // Don't hand the importer a privileged framebuffer descriptor.
    close(fb);
    fb = -1;
    // Only --game reaches here with the exclusive launch/USB lock held.
    bool has_clock = game && (access(FLIP_CPU_CLOCK_RATE, F_OK) == 0 || errno != ENOENT);
    if (has_clock && !restore_cpu_clock()) {
        clock_error = "CPU CLOCK NOT RESTORED; RESTART";
        goto done;
    }
    if (!interrupted) {
        if (mhz && !set_cpu_clock(mhz)) {
            perror("Cannot set CPU clock");
            clock_error = "CPU SPEED COULD NOT BE SET";
        } else {
            result = supervise(saved[0].st_rdev, console_app, game, message, cap);
            if (game && !result && !interrupted && !save_game_config()) {
                snprintf(message, cap, "RETROARCH CONFIG NOT SAVED");
                result = 1;
            }
        }
        // A failed sysfs write can have changed the PLL before returning an error.
        if (mhz && has_clock && !restore_cpu_clock()) {
            result = 1;
            clock_error = "CPU CLOCK NOT RESTORED; RESTART";
        }
    }
    ioctl(0, VT_ACTIVATE, 1);
    ioctl(0, KDSKBMODE, keyboard);
    tcsetattr(0, TCSAFLUSH, &console);
    fb = open(nodes[0], O_RDWR | O_CLOEXEC);
    if (fb >= 0) {
        mode.activate = FB_ACTIVATE_NOW;
        ioctl(fb, FBIOPUT_VSCREENINFO, &mode);
        ioctl(fb, FBIOBLANK, FB_BLANK_UNBLANK);
    }
done:
    if (fb >= 0) close(fb);
    for (int i = 0; i < COUNT; i++) {
        if (!saved[i].st_mode) continue;
        if (chown(nodes[i], -1, saved[i].st_gid) || chmod(nodes[i], saved[i].st_mode)) {
            perror(nodes[i]);
            result = 1;
        }
    }
    if (keys >= 0) close(keys);
    if (clock_error) {
        snprintf(message, cap, "%s", clock_error);
    } else if (game && result) {
        int error = open(GAME_ERROR, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
        struct stat st;
        if (error >= 0) {
            ssize_t n = !fstat(error, &st) && S_ISREG(st.st_mode) ?
                        read(error, message, cap - 1) : 0;
            if (n > 0) {
                message[n] = 0;
                message[strcspn(message, "\r\n")] = 0;
            }
            close(error);
        }
    }
    if (persistent && !result && (interrupted || !save_state(persistent))) {
        fputs("App data not saved. Check space and state limits.\n", stderr);
        result = 1;
    }
    if (umount2(WORK, MNT_DETACH)) {
        perror("Cannot release app tmpfs");
        result = 1;
    }
    return result;
}


int main(int argc, char **argv)
{
    if (getuid()) return 1;
    struct app_profile profile;
    if (argc == 2 && !strncmp(argv[1], "--app=", 6)) {
        if (!app_profile_builtin(argv[1] + 6, &profile) || !profile.supervised) return 1;
        return restore_before_app(false) ? devices(&profile, NULL, 0, NULL, 0) : 1;
    }
    bool boot = argc == 8 && !strcmp(argv[7], "--boot");
    bool game = (argc == 7 || boot) && !strcmp(argv[1], "--game");
    if (argc == 1 && fcntl(ARCHIVE, F_GETFD) >= 0) {
        if (!lock_data()) {
            fputs("DATA BUSY; TRY AGAIN\n", stderr);
            return 1;
        }
        int result = 1;
        if (restore_before_app(true)) {
            if (select_state(ARCHIVE)) result = devices(NULL, NULL, 0, NULL, 0);
            else fputs("Cannot check IPK persistence\n", stderr);
        }
        rmdir(USB_LOCK);
        return result;
    }
    if (!game) return 1;
    unsigned int mhz;
    char extra;
    if (sscanf(argv[6], "%u%c", &mhz, &extra) != 1 || (mhz && !flip_cpu_supported(mhz))) return 1;

    // Check DATA after acquiring the same lock as USB mode changes.
    char message[128] = "GAME COULD NOT START OR STOPPED";
    if (mkdir(USB_LOCK, 0700)) {
        strcpy(message, "DATA BUSY; TRY AGAIN");
    } else {
        if (!access(FLIP_RUN "/flip-usb.ffs", F_OK))
            strcpy(message, "TURN USB FILE TRANSFER OFF");
        else if (access(FLIP_RUN "/flip-data.mounted", F_OK))
            strcpy(message, "DATA IS NOT MOUNTED");
        else if (!devices(NULL, &argv[2], mhz, message, sizeof message) && !interrupted) {
            // Commit only after device and clock restoration, still under the DATA lock.
            // A boot launch is already first in Recently Played.
            if (!boot && !atomic_save(RECENT, write_recent, argv[2]))
                strcpy(message, "GAME HISTORY NOT SAVED");
            else
                strcpy(message, "0");
        }
        rmdir(USB_LOCK);
    }
    if (interrupted) return 1;
    // The subreaper flag survives exec; only the app helper may adopt orphans.
    if (prctl(PR_SET_CHILD_SUBREAPER, 0, 0, 0, 0)) {
        perror("Cannot release app supervision");
        return 1;
    }
    char *args[] = {FLIP_BIN "/flip-launcher", "--resume-game", argv[2], message, NULL};
    if (boot && strcmp(message, "0")) {
        boot_failure("helper", message);
        args[1] = NULL; // Plain Home. Neither retry --boot nor reopen Games.
    }
    execv(args[0], args);
    perror("Cannot reopen Flip Launcher");
    return 1;
}
