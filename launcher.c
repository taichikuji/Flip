/* Replaceable V90 home screen. System and recovery actions stay in flip-menu. */
#include "apps.h"
#include "battery.h"
#include "keypad.h"
#include "theme.h"
#include "screen.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

enum { SETTINGS, DISPLAY, APPS, TILE_COUNT };
static const char *const names[] = {"SETTINGS", "DISPLAY", "APPS"};
enum { BRIGHTNESS_STEP = 20 };

static long long now_ms(void)
{
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC, &time) < 0)
        return -1;
    return (long long)time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

// Every new press passes through the same filter, including the tool bypass.
static int key_press(int fd, bool *dropped, long long deadline)
{
    for (;;) {
        int timeout = -1;
        if (deadline >= 0) {
            long long now = now_ms();
            if (now < 0 || now >= deadline)
                return 0;
            timeout = (int)(deadline - now);
        }
        struct pollfd input = { .fd = fd, .events = POLLIN };
        int ready = poll(&input, 1, timeout);
        if (ready < 0 && errno == EINTR)
            continue;
        if (ready <= 0)
            return ready;
        struct flip_event ev;
        ssize_t size = read(fd, &ev, sizeof(ev));
        if (size < 0 && errno == EINTR)
            continue;
        if (size != (ssize_t)sizeof(ev))
            return -1;
        if (ev.type == EV_SYN && ev.code == SYN_DROPPED)
            *dropped = true;
        if (ev.type == EV_SYN && ev.code == SYN_REPORT)
            *dropped = false;
        if (!*dropped && ev.type == EV_KEY && ev.value == 1)
            return ev.code;
    }
}

static bool write_level(int value, bool preview)
{
    if (!preview)
        return screen_set_light(value);
    printf("brightness %d\n", value);
    return true;
}

static void draw(unsigned selected, bool opened, int level, int max,
                 int charge, bool charging, bool preview)
{
    int percent = max > 0 ? (level * 100 + max / 2) / max : -1;
    if (preview) {
        printf("page %s %s\n", names[selected], opened ? "open" : "focus");
        return;
    }
    screen_launcher(selected, opened, percent, charge, charging);
}

static bool run_system_app(const char *path, const char *arg, bool *ok)
{
    // Give the existing menu exclusive access to the framebuffer and keypad.
    screen_close();
    pid_t pid = fork();
    if (pid == 0) {
        execl(path, path, arg, (char *)NULL);
        _exit(127);
    }
    if (pid < 0) {
        *ok = false;
        return screen_open();
    }
    int status;
    pid_t result;
    do {
        result = waitpid(pid, &status, 0);
    } while (result < 0 && errno == EINTR);
    *ok = result == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    return screen_open();
}

int main(int argc, char **argv)
{
    if (argc == 4 && !strcmp(argv[1], "--frame"))
        return screen_preview(argv[2], argv[3]);
    const bool preview = argc == 3 && !strcmp(argv[1], "--preview");
    if (argc != 1 && !preview)
        return 2;

    if (!preview)
        screen_set_theme(theme_load());
    int fd = preview ? open(argv[2], O_RDONLY | O_CLOEXEC) : keypad_open();
    if (fd < 0)
        return 1;
    if (!preview && !screen_open()) {
        close(fd);
        return 1;
    }

    bool dropped = false;
    unsigned selected = SETTINGS;
    int max = preview ? 5 : screen_light(true);
    int level = preview ? 3 : screen_light(false);
    if (max <= 0 || level <= 0 || level > max)
        max = -1;
    bool blank = false, opened = false;
    int folder = -1;
    char apps[APP_LIMIT + 1][APP_NAME];
    const bool music_available = !preview && access("/bin/flip-music", X_OK) == 0;
    size_t app_count = 0, app_index = 0;
    struct battery_filter battery = {0};
    int charge = preview ? -1 : battery_smooth(&battery, battery_mv());
    bool charging = !preview && battery_charging();
    draw(selected, opened, level, max, charge, charging, preview);
    long long refresh = preview ? -1 : now_ms() + 10000;
    for (;;) {
        int key = key_press(fd, &dropped, refresh);
        if (key < 0)
            break;
        if (!preview && (key == 0 || now_ms() >= refresh)) {
            int next = battery_smooth(&battery, battery_mv());
            bool plugged = battery_charging();
            if ((next != charge || plugged != charging) && !blank &&
                !(opened && selected == APPS && app_count > 0))
                draw(selected, opened, level, max, next, plugged, false);
            charge = next;
            charging = plugged;
            refresh = now_ms() + 10000;
        }
        if (key == 0)
            continue;

        // Miyoo layout 1 maps the physical centre/Home button to right Ctrl.
        // Ignore every other press in the dark, and consume the wake press here.
        if (key == KEY_RIGHTCTRL) {
            if (max > 0 && write_level(blank ? level : 0, preview)) {
                blank = !blank;
                if (!blank && !preview) {
                    if (opened && selected == APPS && app_count > 0)
                        screen_app(apps[app_index], app_index + 1, app_count, charge, charging, "A RUN");
                    else
                        draw(selected, opened, level, max, charge, charging, false);
                }
            }
            continue;
        }
        if (blank)
            continue;
        if (opened) {
            if (key == KEY_LEFTCTRL) {
                opened = false;
                if (folder >= 0) {
                    close(folder);
                    folder = -1;
                }
            } else if (selected == APPS && app_count > 0) {
                if (key == KEY_LEFT || key == KEY_RIGHT) {
                    app_index = (app_index + (key == KEY_LEFT ? app_count - 1 : 1)) % app_count;
                    screen_app(apps[app_index], app_index + 1, app_count, charge, charging, "A RUN");
                    continue;
                }
                if (key != KEY_LEFTALT)
                    continue;
                close(fd);
                fd = -1;
                bool failed;
                if (music_available && app_index == 0) {
                    bool ok;
                    if (!run_system_app("/bin/flip-music", NULL, &ok))
                        break;
                    failed = !ok;
                } else {
                    screen_close();
                    failed = app_run(folder, apps[app_index]);
                    if (!screen_open())
                        break;
                }
                if ((fd = keypad_open()) < 0)
                    break;
                dropped = false;
                screen_app(apps[app_index], app_index + 1, app_count, charge, charging,
                           failed ? "APP FAILED" : "APP FINISHED");
                continue;
            } else if (selected == DISPLAY && max > 0 && (key == KEY_LEFT || key == KEY_RIGHT)) {
                const int scaled = level * (100 / BRIGHTNESS_STEP);
                // Between steps, move to the next step in the requested direction.
                int step = key == KEY_RIGHT ? scaled / max + 1 : (scaled + max - 1) / max - 1;
                if (step >= 1 && step <= 100 / BRIGHTNESS_STEP) {
                    int next = (max * step * BRIGHTNESS_STEP + 50) / 100;
                    if (next < 1)
                        next = 1;
                    if (write_level(next, preview))
                        level = next;
                }
            } else {
                continue;
            }
        } else if (key == KEY_LEFT || key == KEY_RIGHT) {
            selected = (selected + (key == KEY_LEFT ? TILE_COUNT - 1 : 1)) % TILE_COUNT;
        } else if (key == KEY_LEFTALT) {
            if (selected == SETTINGS) {
                if (preview)
                    puts("settings");
                else {
                    // There must be no second evdev queue collecting settings input.
                    close(fd);
                    fd = -1;
                    bool ok;
                    if (!run_system_app("/bin/flip-menu", "--from-launcher", &ok) || !ok ||
                        (fd = keypad_open()) < 0)
                        break;
                    dropped = false;
                    screen_set_theme(theme_load());
                }
            } else {
                opened = true;
                if (selected == APPS && !preview) {
                    folder = open(APP_DIR, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
                    app_count = music_available ? 1 : 0;
                    if (music_available)
                        strcpy(apps[0], "Music");
                    if (folder >= 0)
                        app_count += apps_scan(folder, apps + app_count);
                    app_index = 0;
                    if (app_count > 0) {
                        screen_app(apps[0], 1, app_count, charge, charging, "A RUN");
                        continue;
                    }
                }
            }
        } else {
            continue;
        }
        draw(selected, opened, level, max, charge, charging, preview);
    }
    if (folder >= 0)
        close(folder);
    if (blank)
        write_level(level, preview);

    screen_close();
    if (fd >= 0)
        close(fd);
    return preview ? 0 : 1;
}
