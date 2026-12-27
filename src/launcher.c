/* Replaceable V90 home screen. System and recovery actions stay in flip-menu. */
#include "apps.h"
#include "app-profile.h"
#include "battery.h"
#include "games.h"
#include "keypad.h"
#include "theme.h"
#include "screen.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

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

static void draw(struct games *games, unsigned home_index, int charge, bool charging, bool preview)
{
    if (preview) {
        printf("home %s\n", games_home_title(games, home_index));
        return;
    }
    games_home_show(games, home_index, charge, charging,
                    access(FLIP_RUN "/flip-data.refused", F_OK) == 0 ||
                    access(FLIP_RUN "/flip-data.mounted", F_OK) != 0);
}

struct apps_page {
    struct app_entry entries[APP_LIMIT + 3];
    size_t count, index;
    int folder;
    enum apps_view view;
    unsigned action, scroll;
    bool loaded, have_output;
    char last[APP_FILENAME], saved[APP_FILENAME], output_app[APP_FILENAME];
    char output[APP_DETAIL], manual[APP_DETAIL], reason[APP_DESCRIPTION];
    const char *notice;
};

static bool selected_has_output(const struct apps_page *p)
{
    return p->have_output && !strcmp(p->last, p->output_app);
}

static void show_apps(bool preview, const struct apps_page *p, int charge, bool charging)
{
    const char *detail = p->view == APPS_MANUAL ? p->manual :
                         selected_has_output(p) ? p->output : NULL;
    const char *status = p->view == APPS_RESULT ? p->reason : p->notice;
    const struct app_entry *app = &p->entries[p->index];
    if (!preview)
        screen_apps(p->entries, p->count, p->index, p->view, p->action, p->scroll,
                    charge, charging, status, detail);
    else if (p->view == APPS_ADD)
        puts("apps help");
    else if (p->view == APPS_ACTIONS)
        printf("options %s %u %s\n", app->title, p->action, app->favorite ? "favorite" : "regular");
    else if (p->view == APPS_MANUAL)
        printf("manual %s: %s\n", app->title, p->manual);
    else if (!p->count)
        puts("apps empty");
    else
        printf("app %s [%s]%s\n", app->title, app->filename, app->favorite ? " *" : "");
    if (preview)
        fflush(stdout);
}

static const char *builtin_id(const struct app_entry *entry)
{
    return !entry->filename[0] ? "music" : entry->filename[0] == '/' ? entry->filename + 1 : NULL;
}

static void refresh_apps(struct apps_page *p, const char *path, bool music)
{
    if (p->folder >= 0)
        close(p->folder);
    p->folder = open(path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    p->count = music ? 1 : 0;
    if (music)
        p->entries[0] = (struct app_entry){
            .title = "Music", .description = "Local music player", .icon = APP_MUSIC,
        };
    p->entries[p->count++] = (struct app_entry){
        .filename = EXPLORER_ID, .title = "Explorer", .description = "Files on DATA", .icon = APP_TOOL,
    };
    p->entries[p->count++] = (struct app_entry){
        .filename = TERMINAL_ID, .title = "Terminal", .description = "Linux shell", .icon = APP_TERMINAL,
    };
    for (size_t i = 0; i < p->count; ++i) {
        struct app_profile profile;
        if (!app_profile_builtin(builtin_id(&p->entries[i]), &profile)) continue;
        if (profile.title[0]) strcpy(p->entries[i].title, profile.title);
        if (profile.description[0]) strcpy(p->entries[i].description, profile.description);
    }
    if (p->folder >= 0) {
        p->count += apps_scan(p->folder, p->entries + p->count);
        char disk[APP_FILENAME];
        apps_load(p->folder, p->entries, p->count, disk);
        if (!p->loaded) {
            strcpy(p->last, disk);
            strcpy(p->saved, disk);
            p->loaded = true;
        }
    }
    // Remaps by filename after a new copy, a rename or a change in sort order.
    p->index = apps_focus(p->entries, p->count, p->last);
    if (p->count)
        strcpy(p->last, p->entries[p->index].filename);
    else
        p->last[0] = 0;
}

static void leave_apps(struct apps_page *p)
{
    if (p->folder < 0)
        return;
    // Do not write to the SD card for every D-pad press.
    if (strcmp(p->last, p->saved) && apps_save(p->folder, p->entries, p->count, p->last))
        strcpy(p->saved, p->last);
    close(p->folder);
    p->folder = -1;
}

// Music and the favorites boundary can interrupt an alphabetical run.
static bool same_group(const struct app_entry *a, const struct app_entry *b)
{
    if (a->favorite != b->favorite || !a->filename[0] || !b->filename[0])
        return false;
    int x = toupper((unsigned char)a->title[0]);
    int y = toupper((unsigned char)b->title[0]);
    return x == y || (isdigit(x) && isdigit(y));
}

static size_t app_group(const struct apps_page *p, bool forward)
{
    size_t i = p->index;
    if (!forward) {
        while (i && same_group(&p->entries[i - 1], &p->entries[i]))
            --i;
    }
    // Both directions land on the first item, even across the end of the list.
    do {
        i = (i + (forward ? 1 : p->count - 1)) % p->count;
    } while (i && same_group(&p->entries[i - 1], &p->entries[i]));
    return i;
}

static size_t app_move(size_t selected, size_t count, int key)
{
    if (key == KEY_UP || key == KEY_DOWN)
        return (selected + (key == KEY_UP ? count - 1 : 1)) % count;
    // A page jump keeps the same row where possible and clamps the last page.
    size_t pages = (count + APP_ROWS - 1) / APP_ROWS;
    if (pages <= 1)
        return selected;
    size_t page = (selected / APP_ROWS + (key == KEY_LEFT ? pages - 1 : 1)) % pages;
    size_t next = page * APP_ROWS + selected % APP_ROWS;
    return next < count ? next : count - 1;
}

static bool run_system_app(const char *path, const char *arg, int *code, char *out)
{
    screen_close();
    int io[] = {-1, -1};
    if (out) {
        out[0] = 0;
        if (pipe2(io, O_CLOEXEC) < 0 || fcntl(io[0], F_SETFL, O_NONBLOCK) < 0) {
            *code = -1;
            if (io[0] >= 0) close(io[0]);
            if (io[1] >= 0) close(io[1]);
            return screen_open();
        }
    }
    pid_t pid = fork();
    if (!pid) {
        // Keep stdin as the VT handle for KD_GRAPHICS; never print to the LCD.
        int quiet = out ? io[1] : open("/dev/null", O_WRONLY | O_CLOEXEC);
        if (quiet < 0 || dup2(quiet, STDOUT_FILENO) < 0 || dup2(quiet, STDERR_FILENO) < 0)
            _exit(126);
        close(quiet);
        execl(path, path, arg, (char *)NULL);
        _exit(127);
    }
    if (io[1] >= 0)
        close(io[1]);
    char ignored[APP_DETAIL];
    *code = app_wait(pid, io[0], out ? out : ignored);
    return screen_open();
}

static void record_output(struct apps_page *p, int code, bool graphical)
{
    p->have_output = code || (!graphical && p->output[0]);
    if (!p->have_output)
        return;
    strcpy(p->output_app, p->last);
    if (!p->output[0])
        strcpy(p->output, "The app did not print any details.");
    if (!code)
        strcpy(p->reason, "APP FINISHED");
    else if (code == APP_UNREADABLE)
        strcpy(p->reason, "APP MISSING OR UNREADABLE");
    else if (code < -1)
        snprintf(p->reason, sizeof p->reason, "STOPPED BY SIGNAL %d", -code - 1);
    else if (code < 0)
        strcpy(p->reason, "COULD NOT START OR WAIT FOR APP");
    else
        snprintf(p->reason, sizeof p->reason, "EXIT CODE %d", code);
    p->scroll = screen_app_scroll_max(APPS_RESULT, p->output);
    p->view = APPS_RESULT;
}

int main(int argc, char **argv)
{
    if (argc == 4 && !strcmp(argv[1], "--frame"))
        return screen_preview(argv[2], argv[3]);
    const bool apps_preview = argc == 4 && !strcmp(argv[1], "--preview-apps");
    const bool preview = apps_preview || (argc == 3 && !strcmp(argv[1], "--preview"));
    const bool resumed = argc == 4 && !strcmp(argv[1], "--resume-game");
    const bool boot = argc == 2 && !strcmp(argv[1], "--boot");
    if (argc != 1 && !preview && !resumed && !boot)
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
    enum { HOME_APPS, HOME_GAMES } selected = resumed ? HOME_GAMES : HOME_APPS;
    int max = preview ? 5 : screen_light(true);
    int level = preview ? 3 : screen_light(false);
    if (max <= 0 || level <= 0 || level > max)
        max = -1;
    bool blank = false, opened = resumed;
    // B may already be down before evdev opens. Never wait for a new press.
    unsigned char keys[KEY_LEFTCTRL / 8 + 1] = {0};
    bool bypass = boot && ioctl(fd, EVIOCGKEY(sizeof keys), keys) >= 0 &&
                  (keys[KEY_LEFTCTRL / 8] & (1u << (KEY_LEFTCTRL % 8)));
    struct games *games = preview ? NULL : games_open(boot && !bypass);
    unsigned home_index = 0;
    if (resumed) {
        games_resume(games, argv[2], argv[3]);
        home_index = games_home_focus(games);
    }
    struct apps_page apps = {.folder = -1};
    const bool app_ui = !preview || apps_preview;
    const bool music_available = apps_preview || (!preview && access("/bin/flip-music", X_OK) == 0);
    const char *app_path = apps_preview ? argv[3] : APP_DIR;
    struct battery_filter battery = {0};
    int charge = preview ? -1 : battery_smooth(&battery, battery_mv());
    bool charging = !preview && battery_charging();
    games_battery(games, charge, charging);
    if (resumed) games_show(games);
    else draw(games, home_index, charge, charging, preview);
    long long refresh = preview ? -1 : now_ms() + 10000;
    for (;;) {
        if (!preview && games_update(games, opened ? NULL : &home_index) && !blank) {
            if (opened && selected == HOME_GAMES) games_show(games);
            else if (!opened) draw(games, home_index, charge, charging, false);
        }
        long long deadline = refresh;
        if (!preview && games_scan_pending(games)) {
            long long scan = now_ms() + 250;
            if (scan < deadline) deadline = scan;
        }
        int key = key_press(fd, &dropped, deadline);
        if (key < 0)
            break;
        if (!preview && now_ms() >= refresh) {
            int next = battery_smooth(&battery, battery_mv());
            bool plugged = battery_charging();
            games_battery(games, next, plugged);
            if ((next != charge || plugged != charging) && !blank) {
                if (opened && selected == HOME_APPS)
                    show_apps(false, &apps, next, plugged);
                else if (opened && selected == HOME_GAMES)
                    games_show(games);
                else
                    draw(games, home_index, next, plugged, false);
            }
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
                    if (opened && selected == HOME_APPS)
                        show_apps(false, &apps, charge, charging);
                    else if (opened && selected == HOME_GAMES)
                        games_show(games);
                    else
                        draw(games, home_index, charge, charging, false);
                }
            }
            continue;
        }
        if (blank)
            continue;
        if (!preview && opened && selected == HOME_GAMES) {
            unsigned focus = games_home_focus(games);
            if (games_key(games, key)) {
                games_show(games);
            } else {
                opened = false;
                home_index = focus;
                draw(games, home_index, charge, charging, false);
            }
            continue;
        }
        const bool quick_power = key == KEY_ENTER;
        if (quick_power || (!opened && key == KEY_LEFTALT && home_index >= games_home_count(games) - 1)) {
            bool from_apps = opened;
            leave_apps(&apps);
            opened = false;
            if (preview)
                puts(quick_power ? "power" : "settings");
            else {
                // Don't keep a second evdev queue collecting keys during the menu.
                close(fd);
                fd = -1;
                int code;
                const char *entry = quick_power ? "--power-from-launcher" : "--from-launcher";
                if (!run_system_app("/bin/flip-menu", entry, &code, NULL) || code ||
                    (fd = keypad_open()) < 0)
                    break;
                dropped = false;
                screen_set_theme(theme_load());
                max = screen_light(true);
                level = screen_light(false);
                if (max <= 0 || level <= 0 || level > max)
                    max = -1;
            }
            if (from_apps) home_index = games_home_count(games) - 2;
        } else if (opened) {
            if (selected == HOME_APPS && apps.view != APPS_LIST) {
                struct app_entry *entry = &apps.entries[apps.index];
                unsigned choices = selected_has_output(&apps) ? 3 : 2;
                if (key == KEY_LEFTCTRL) {
                    apps.view = apps.view == APPS_MANUAL ? APPS_ACTIONS : APPS_LIST;
                } else if ((apps.view == APPS_MANUAL || apps.view == APPS_RESULT) &&
                           (key == KEY_UP || key == KEY_DOWN)) {
                    const char *detail = apps.view == APPS_MANUAL ? apps.manual : apps.output;
                    if (key == KEY_UP && apps.scroll)
                        --apps.scroll;
                    else if (key == KEY_DOWN && apps.scroll < screen_app_scroll_max(apps.view, detail))
                        ++apps.scroll;
                    else
                        continue;
                    if (preview)
                        printf("scroll %u\n", apps.scroll);
                } else if (apps.view == APPS_ACTIONS && (key == KEY_UP || key == KEY_DOWN)) {
                    apps.action = (apps.action + (key == KEY_UP ? choices - 1 : 1)) % choices;
                } else if (apps.view == APPS_ACTIONS && key == KEY_LEFTALT) {
                    if (apps.action == 1) {
                        app_manual(apps.folder, entry, apps.manual);
                        apps.scroll = 0;
                        apps.view = APPS_MANUAL;
                    } else if (apps.action == 2) {
                        apps.scroll = screen_app_scroll_max(APPS_RESULT, apps.output);
                        apps.view = APPS_RESULT;
                    } else {
                        entry->favorite = !entry->favorite;
                        if (apps_save(apps.folder, apps.entries, apps.count, apps.last)) {
                            strcpy(apps.saved, apps.last);
                            apps.index = apps_focus(apps.entries, apps.count, apps.last);
                            apps.notice = NULL;
                        } else {
                            entry->favorite = !entry->favorite;
                            apps.notice = "COULD NOT SAVE FAVORITE";
                        }
                        apps.view = APPS_LIST;
                    }
                } else {
                    continue;
                }
                show_apps(preview, &apps, charge, charging);
                continue;
            }
            if (key == KEY_LEFTCTRL) {
                opened = false;
                leave_apps(&apps);
                // The catalog may have changed or been released while in Apps.
                home_index = games_home_count(games) - 2;
            } else if (selected == HOME_APPS && app_ui) {
                if (key == KEY_LEFTSHIFT || (!apps.count && key == KEY_LEFTALT)) {
                    apps.view = APPS_ADD;
                } else if (key == KEY_SPACE) { // Physical Y refreshes even the empty list.
                    refresh_apps(&apps, app_path, music_available);
                    apps.notice = apps.folder < 0 ? "DATA/APPS UNAVAILABLE" : "LIST REFRESHED";
                    if (preview)
                        puts("apps refreshed");
                } else if (apps.count && key == KEY_ESC) { // Physical Select.
                    apps.view = APPS_ACTIONS;
                    apps.action = 0;
                } else if (apps.count && (key == KEY_UP || key == KEY_DOWN ||
                                          key == KEY_LEFT || key == KEY_RIGHT ||
                                          key == KEY_TAB || key == KEY_BACKSPACE)) {
                    apps.index = key == KEY_TAB || key == KEY_BACKSPACE
                        ? app_group(&apps, key == KEY_BACKSPACE)
                        : app_move(apps.index, apps.count, key);
                    strcpy(apps.last, apps.entries[apps.index].filename);
                    apps.notice = NULL;
                } else if (apps.count && key == KEY_LEFTALT) {
                    const struct app_entry *entry = &apps.entries[apps.index];
                    const char *id = builtin_id(entry);
                    if (preview) {
                        printf("run %s\n", id ? entry->title : entry->filename);
                    } else {
                        // Keep the catalog on DATA while another app owns the
                        // screen. Reopen it only when Games is displayed.
                        games_release_cache(games);
                        close(fd);
                        fd = -1;
                        int code = APP_UNREADABLE;
                        if (id) {
                            struct app_profile profile;
                            if (!app_profile_builtin(id, &profile)) {
                                strcpy(apps.output, "Missing factory app profile.");
                            } else if (profile.supervised) {
                                char arg[40];
                                snprintf(arg, sizeof arg, "--app=%s", id);
                                if (!run_system_app("/bin/flip-helper", arg, &code, apps.output)) break;
                            } else if (!run_system_app(profile.target, NULL, &code, apps.output)) break;
                        } else {
                            if (entry->ipk) screen_close();
                            code = app_run(apps.folder, entry, apps.output);
                            if (entry->ipk && !screen_open()) break;
                        }
                        if ((fd = keypad_open()) < 0)
                            break;
                        dropped = false;
                        record_output(&apps, code, id || entry->ipk);
                    }
                } else {
                    continue;
                }
                show_apps(preview, &apps, charge, charging);
                continue;
            } else {
                continue;
            }
        } else if (key == KEY_UP || key == KEY_DOWN || key == KEY_LEFT || key == KEY_RIGHT) {
            unsigned count = games_home_count(games);
            if (home_index >= count) home_index = count - 1;
            if ((key == KEY_UP || key == KEY_LEFT) && home_index) --home_index;
            if ((key == KEY_DOWN || key == KEY_RIGHT) && home_index + 1 < count) ++home_index;
        } else if (key == KEY_LEFTALT || key == KEY_LEFTSHIFT) {
            bool options = key == KEY_LEFTSHIFT;
            if (options ? games_home_options(games, home_index) : games_home_enter(games, home_index)) {
                selected = HOME_GAMES;
                opened = true;
                games_show(games);
                continue;
            }
            if (options) {
                draw(games, home_index, charge, charging, preview);
                continue;
            }
            selected = HOME_APPS;
            opened = true;
            if (app_ui) {
                refresh_apps(&apps, app_path, music_available);
                apps.view = APPS_LIST;
                apps.notice = NULL;
                show_apps(preview, &apps, charge, charging);
                continue;
            }
        } else {
            continue;
        }
        draw(games, home_index, charge, charging, preview);
    }
    leave_apps(&apps);
    games_close(games);
    if (blank)
        write_level(level, preview);

    screen_close();
    if (fd >= 0)
        close(fd);
    return preview ? 0 : 1;
}
