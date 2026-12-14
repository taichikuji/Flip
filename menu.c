/* Settings and recovery share this binary, separately from the launcher. */
#include "screen.h"
#include "keypad.h"
#include "theme.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *const labels[] = {"Theme", "Display", "USB tools", "Restart", "Shut down"};

static void draw(unsigned selected, bool confirm, bool proceed)
{
    if (screen_menu(selected, confirm, proceed))
        return;
    printf("\033[2J\033[H\n  FLIP\n  Settings\n");
    if (confirm) {
        printf("  %s?\n\n  %s Cancel\n  %s Confirm\n\n",
            labels[selected], proceed ? " " : ">",
            proceed ? ">" : " ");
        printf("  Up/Down Move   A Select   B Back\n");
    } else {
        for (unsigned option = 0; option < SETTING_COUNT; ++option)
            printf("  %s %s\n", selected == option ? ">" : " ", labels[option]);
        putchar('\n');
        printf("  Up/Down Move   A Select\n");
    }
    fflush(stdout);
}

enum { USB_SERIAL, USB_FILES, USB_OFF, USB_LOG, USB_COUNT };

static void draw_usb(unsigned selected, const char *status)
{
    if (screen_usb(selected, status))
        return;
    printf("\033[2J\033[H\n  FLIP\n  USB tools\n  %s\n", status);
    static const char *const labels[] = {"Serial console", "File transfer", "USB off", "Save USB log"};
    for (unsigned i = 0; i < USB_COUNT; ++i)
        printf("  %s %s\n", i == selected ? ">" : " ", labels[i]);
    puts("  A Select   B Back   Up/Down Move");
    fflush(stdout);
}

static void draw_theme(unsigned candidate, unsigned saved, bool failed, bool preview)
{
    if (preview) {
        printf("theme preview %s\n", themes[candidate].id);
    } else if (!screen_theme(candidate, saved, failed)) {
        printf("\033[2J\033[H\n  FLIP\n  Theme: %s\n%s\n  A Apply   B Back\n",
               themes[candidate].label, failed ? "  Not saved. Check FLIPDATA." : "");
        fflush(stdout);
    }
}

static int welcome(const char *fixture)
{
    int fd = fixture ? open(fixture, O_RDONLY | O_CLOEXEC) : keypad_open();
    if (fd < 0)
        return 1;
    if (!fixture && !screen_open()) {
        close(fd);
        return 1;
    }
    unsigned page = 0;
    bool dropped = false;
    int result = 1;
    for (;;) {
        if (fixture)
            printf("welcome %u\n", page + 1);
        else if (!screen_welcome(page))
            break;
        // Only a new A press can advance; holding A never skips a card.
        for (;;) {
            struct flip_event event;
            ssize_t len = read(fd, &event, sizeof(event));
            if (len < 0 && errno == EINTR)
                continue;
            if (len != (ssize_t)sizeof(event))
                goto done;
            if (event.type == EV_SYN) {
                if (event.code == SYN_DROPPED)
                    dropped = true;
                if (event.code == SYN_REPORT)
                    dropped = false;
            }
            if (dropped || event.type != EV_KEY || event.value != 1)
                continue;
            if (event.code == KEY_LEFTALT) {
                if (++page == WELCOME_PAGES) {
                    result = 0;
                    goto done;
                }
                break;
            }
            if (event.code == KEY_LEFTCTRL && page != 0) {
                --page;
                break;
            }
        }
    }

done:
    close(fd);
    if (result != 0)
        screen_close();
    // On success the next storage stage takes over the same graphics console.
    return result;
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--welcome"))
        return welcome(NULL);
    if (argc == 3 && !strcmp(argv[1], "--preview-welcome"))
        return welcome(argv[2]);
    if (argc == 4 && strcmp(argv[1], "--frame") == 0)
        return screen_preview(argv[2], argv[3]);
    if (argc == 3 && !strcmp(argv[1], "--setup-stage")) {
        enum setup_stage stage;
        if (!strcmp(argv[2], "prepare"))
            stage = SETUP_PREPARE;
        else if (!strcmp(argv[2], "format"))
            stage = SETUP_FORMAT;
        else if (!strcmp(argv[2], "before-restart"))
            stage = SETUP_FORMAT_BEFORE;
        else if (!strcmp(argv[2], "restart"))
            stage = SETUP_RESTART;
        else
            return 1;
        if (!screen_open())
            return 1;
        // Leave the frame visible through partition changes and until handoff.
        return !screen_setup(stage);
    }
    // Preview consumes test input records without opening hardware or running commands.
    const bool preview = argc == 3 && strcmp(argv[1], "--preview") == 0;
    const bool from_launcher = argc == 2 && !strcmp(argv[1], "--from-launcher");
    if (argc != 1 && !preview && !from_launcher)
        return 2;

    int fd = preview ? open(argv[2], O_RDONLY | O_CLOEXEC) : keypad_open();
    if (fd < 0) {
        puts("\033[2J\033[H\n  FLIP\n\n  No keypad found. Retrying...");
        sleep(3);
        return 1;
    }

    unsigned saved_theme = preview ? 0 : theme_load();
    unsigned candidate = saved_theme;
    screen_set_theme(saved_theme);
    if (!preview)
        screen_open();
    unsigned selected = 0;
    bool usb = false, choosing_theme = false, display = false;
    int level = 0, max = 0;
    unsigned usb_choice = 0;
    const char *usb_status = "SERIAL TRUSTED HOST ONLY";
    bool confirm = false, proceed = false, dropped = false, return_home = false;
    draw(selected, confirm, proceed);
    int hidden_level = -1;
    for (;;) {
        struct flip_event event;
        ssize_t size = read(fd, &event, sizeof(event));
        if (size < 0 && errno == EINTR)
            continue;
        if (size != (ssize_t)sizeof(event))
            break;
        if (event.type == EV_SYN) {
            if (event.code == SYN_DROPPED)
                dropped = true;
            if (event.code == SYN_REPORT)
                dropped = false;
        }
        // After SYN_DROPPED, discard input until the next complete evdev report.
        if (dropped || event.type != EV_KEY ||
            (event.value != 1 && !(choosing_theme && event.value == 2 &&
              (event.code == KEY_UP || event.code == KEY_DOWN))))
            continue;

        if (!preview && event.code == KEY_RIGHTCTRL) {
            if (hidden_level > 0) {
                if (screen_set_light(hidden_level))
                    hidden_level = -1;
            } else {
                int level = screen_light(false);
                if (level > 0 && screen_set_light(0))
                    hidden_level = level;
            }
            continue;
        }
        if (hidden_level > 0)
            continue;

        if (display) {
            if (event.code == KEY_LEFTCTRL) {
                display = false;
                draw(selected, confirm, proceed);
            } else if (max > 0 && (event.code == KEY_LEFT || event.code == KEY_RIGHT)) {
                int scaled = level * 5;
                int step = event.code == KEY_RIGHT ? scaled / max + 1 : (scaled + max - 1) / max - 1;
                if (step >= 1 && step <= 5) {
                    int next = (max * step + 2) / 5;
                    if (next < 1)
                        next = 1;
                    if (preview || screen_set_light(next)) {
                        level = next;
                        if (preview)
                            printf("brightness %d\n", level);
                        else
                            screen_display(level * 100 / max);
                    }
                }
            }
            continue;
        }

        if (choosing_theme) {
            if (event.code == KEY_LEFTALT) {
                if (!preview && !theme_save(candidate)) {
                    draw_theme(candidate, saved_theme, true, false);
                    continue;
                }
                saved_theme = candidate;
                if (preview)
                    printf("theme saved %s\n", themes[saved_theme].id);
            } else if (event.code == KEY_UP) {
                candidate = (candidate + theme_count - 1) % theme_count;
            } else if (event.code == KEY_DOWN) {
                candidate = (candidate + 1) % theme_count;
            } else if (event.code == KEY_LEFT || event.code == KEY_RIGHT) {
                unsigned pages = (theme_count + THEME_ROWS - 1) / THEME_ROWS;
                unsigned page = (candidate / THEME_ROWS +
                           (event.code == KEY_LEFT ? pages - 1 : 1)) % pages;
                candidate = page * THEME_ROWS;
            } else if (event.code != KEY_LEFTCTRL) {
                continue;
            }

            if (event.code == KEY_LEFTALT || event.code == KEY_LEFTCTRL) {
                choosing_theme = false;
                screen_set_theme(saved_theme);
                if (preview)
                    printf("theme active %s\n", themes[saved_theme].id);
                draw(selected, confirm, proceed);
            } else {
                draw_theme(candidate, saved_theme, false, preview);
            }
            continue;
        }

        if (usb) {
            if (event.code == KEY_LEFTCTRL) {
                usb = false;
                draw(selected, confirm, proceed);
                continue;
            }
            if (event.code == KEY_UP || event.code == KEY_DOWN) {
                usb_choice = (usb_choice + (event.code == KEY_UP ? USB_COUNT - 1 : 1)) % USB_COUNT;
            } else if (event.code == KEY_LEFTALT) {
                static const char *const commands[] = {
                    "/etc/flip-usb serial", "/etc/flip-usb files",
                    "/etc/flip-usb off", "/etc/flip-usb log"
                };
                static const char *const ready[] = {
                    "SERIAL STARTED CHECK MAC", "MTP STARTED CHECK MAC",
                    "USB OFF", "LOG SNAPSHOT TAKEN"
                };
                if (preview) {
                    puts(commands[usb_choice]);
                } else {
                    draw_usb(usb_choice, "WORKING");
                    usb_status = system(commands[usb_choice]) == 0
                        ? ready[usb_choice] : "FAILED CHECK FLIPUSB LOG";
                }
            } else {
                continue;
            }
            draw_usb(usb_choice, usb_status);
            continue;
        }

        switch (event.code) {
        case KEY_UP:
        case KEY_DOWN:
            if (confirm)
                proceed = !proceed;
            else
                selected = (selected + (event.code == KEY_UP ? SETTING_COUNT - 1 : 1))
                           % SETTING_COUNT;
            break;
        case KEY_LEFTCTRL: // Physical B, Miyoo layout 1.
            if (from_launcher && !confirm) {
                return_home = true;
                goto done;
            }
            confirm = false;
            proceed = false;
            break;
        case KEY_LEFTALT: // Physical A, Miyoo layout 1.
            if (!confirm && selected == SETTING_THEME) {
                candidate = saved_theme;
                choosing_theme = true;
                draw_theme(candidate, saved_theme, false, preview);
                continue;
            }
            if (!confirm && selected == SETTING_DISPLAY) {
                display = true;
                max = preview ? 5 : screen_light(true);
                level = preview ? 3 : screen_light(false);
                if (level <= 0 || level > max)
                    max = -1;
                screen_display(max > 0 ? level * 100 / max : -1);
                continue;
            }
            if (!confirm && selected == SETTING_USB) {
                usb = true;
                draw_usb(usb_choice, usb_status);
                continue;
            } else if (!confirm) {
                confirm = true;
                proceed = false;
            } else if (!proceed) {
                confirm = false;
            } else {
                const char *action = selected == SETTING_SHUTDOWN ? "poweroff" : "reboot";
                if (!screen_status(selected == SETTING_SHUTDOWN ? "SHUTTING DOWN" : "RESTARTING",
                                   selected == SETTING_SHUTDOWN ? "WAIT 5S THEN SWITCH OFF" : "BACK IN A MOMENT")) {
                    printf("\033[2J\033[H\n  FLIP\n\n");
                    puts(selected == SETTING_SHUTDOWN ? "  Shutting down...\n  Wait 5 seconds, then switch OFF."
                                  : "  Restarting...");
                    fflush(stdout);
                }
                if (preview) {
                    puts(action);
                    close(fd);
                    return 0;
                }
                if (system(selected == SETTING_SHUTDOWN ? "/bin/poweroff" : "/bin/reboot") == 0) {
                    // PID 1 completes shutdown; don't let it respawn the menu.
                    for (;;)
                        pause();
                }
                if (!screen_status("POWER", "REQUEST FAILED"))
                    puts("  Couldn't request shutdown/restart.");
                fflush(stdout);
                sleep(3);
                confirm = false;
                proceed = false;
            }
            break;
        default:
            continue;
        }
        draw(selected, confirm, proceed);
    }
done:
    if (hidden_level > 0)
        screen_set_light(hidden_level);
    screen_close();
    close(fd);
    return preview || return_home ? 0 : 1;
}
