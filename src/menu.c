/* Settings and recovery share this binary, separately from the launcher. */
#include "screen.h"
#include "sound.h"
#include "keypad.h"
#include "theme.h"
#include "settings.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <linux/kd.h>
#include <sys/ioctl.h>
#include <linux/input.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define POWEROFF_MARKER "/run/flip-poweroff-requested"

enum { BRIGHTNESS_STEPS = 20, HOLD_DELAY_MS = 250, HOLD_REPEAT_MS = 65 };

static long long brightness_now_ms(void)
{
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC, &time) < 0)
        return -1;
    return (long long)time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

static const char *const labels[] = {"Theme", "Brightness", "Sound", "USB tools", "Help", "Auto-start last played game", "Restart", "Shut down"};

static void draw(unsigned selected, bool confirm, bool proceed, bool autostart)
{
    if (screen_menu(selected, confirm, proceed, autostart))
        return;
    printf("\033[2J\033[H\n  FLIP\n  Settings\n");
    if (confirm) {
        printf("  %s?\n\n  %s Cancel\n  %s Confirm\n\n",
            labels[selected], proceed ? " " : ">",
            proceed ? ">" : " ");
        printf("  Up/Down Move   A Select   B Back\n");
    } else {
        for (unsigned option = 0; option < SETTING_COUNT; ++option)
            printf("  %s %s%s\n", selected == option ? ">" : " ", labels[option],
                   option == SETTING_AUTOSTART ? (autostart ? " On" : " Off") : "");
        putchar('\n');
        printf("  Up/Down Move   A Select\n");
    }
    fflush(stdout);
}

static void draw_sound(int level, const char *status)
{
    if (!screen_sound(level, status)) {
        printf("\033[2J\033[H\n  FLIP\n  Sound\n  %d of %d\n  %s\n",
               level, SOUND_MAX, status);
        fflush(stdout);
    }
}

static void draw_guide(unsigned page, bool preview)
{
    if (preview)
        printf("guide %u\n", page + 1);
    else if (!screen_guide(page)) {
        printf("\033[2J\033[H\n  Quick guide (%u/2)\n", page + 1);
        puts(page ? "  Copy MP3s to DATA/Music and scripts or app folders to DATA/Apps.\n"
                    "  Shut down, switch off and use a card reader. Or use USB File Transfer (MTP)."
                  : "  D-pad moves, A opens, B goes back.\n"
                    "  Select opens app options. X shows how to add apps.");
        puts("  Left/Right Page   B Back");
        fflush(stdout);
    }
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
               themes[candidate].label, failed ? "  Not saved. Check DATA." : "");
        fflush(stdout);
    }
}

static int welcome(const char *fixture, bool clean_install)
{
    int fd = fixture ? open(fixture, O_RDONLY | O_CLOEXEC) : keypad_open();
    if (fd < 0)
        return 1;
    if (!fixture && !screen_open()) {
        close(fd);
        return 1;
    }
    unsigned page = 0;
    bool dropped = false, first_frame = true;
    int result = 1;
    for (;;) {
        if (fixture)
            printf("welcome %u\n", page + 1);
        else if (!screen_welcome(page, clean_install))
            break;
        else if (first_frame) {
            // Record the framebuffer write before blocking on the first key.
            // Returning to page one with B must not write the card again.
            first_frame = false;
            (void)system("/etc/flip-checkpoint 'FLIPDATA: welcome frame 1 written'");
        }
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
    if (argc == 2 && !strcmp(argv[1], "--graphics-console"))
        return !screen_console(true);
    if (argc == 2 && !strcmp(argv[1], "--text-console"))
        return !screen_console(false);
    if (argc == 3 && !strcmp(argv[1], "--shutdown-stage")) {
        const char *title = "Shutting down", *line;
        if (!strcmp(argv[2], "usb"))
            line = "Closing USB";
        else if (!strcmp(argv[2], "data"))
            line = "Unmounting SD card";
        else if (!strcmp(argv[2], "sync"))
            line = "Saving DATA";
        else if (!strcmp(argv[2], "ready")) {
            title = "Power off";
            line = "Safe to switch off";
        } else if (!strcmp(argv[2], "failed"))
            line = "SD cleanup not confirmed";
        else
            return 2;
        if (!screen_open() || !screen_status(title, line)) {
            int tty = open("/dev/tty1", O_RDWR | O_CLOEXEC);
            if (tty >= 0) {
                ioctl(tty, KDSETMODE, KD_TEXT);
                dprintf(tty, "\033[2J\033[H\n  %s\n  %s\n", title, line);
                close(tty);
            }
        }
        screen_close();
        return 0;
    }

    if (argc == 2 && !strcmp(argv[1], "--init-settings")) {
        // PID 1 calls this once, after DATA has been mounted if available.
        int max = screen_light(true);
        int level = setting_number("brightness", NULL, 0);
        bool light_ok = true;
        if (max > 0) {
            if (level < 1 || level > max)
                level = screen_light(false) == 0 ? (max > 1 ? max / 2 : 1) : 0;
            if (level) light_ok = screen_set_light(level);
        }
        int volume = sound_saved();
        bool applied = sound_apply(volume);
        FILE *log = fopen(FLIP_RUN "/flip-boot.log", "a");
        if (log) {
            if (!light_ok) fputs("SETTINGS: backlight write failed\n", log);
            fprintf(log, "SETTINGS: DATA %s, volume %d, mixer %s\n",
                    access(MOUNTED, F_OK) ? "absent" : "mounted", volume,
                    applied ? "verified" : "write/readback failed");
            fclose(log);
        }
        return 0;
    }

    if (argc == 2 && (!strcmp(argv[1], "--welcome") ||
                      !strcmp(argv[1], "--welcome-clean-install")))
        return welcome(NULL, !strcmp(argv[1], "--welcome-clean-install"));
    if (argc == 3 && !strcmp(argv[1], "--preview-welcome"))
        return welcome(argv[2], false);
    if (argc == 4 && strcmp(argv[1], "--frame") == 0)
        return screen_preview(argv[2], argv[3]);
    if (argc == 3 && !strcmp(argv[1], "--setup-stage")) {
        enum setup_stage stage;
        if (!strcmp(argv[2], "prepare"))
            stage = SETUP_PREPARE;
        else if (!strcmp(argv[2], "format"))
            stage = SETUP_FORMAT;
        else if (!strcmp(argv[2], "finalize"))
            stage = SETUP_FORMAT_BEFORE;
        else if (!strcmp(argv[2], "ready"))
            stage = SETUP_READY;
        else if (!strcmp(argv[2], "continue"))
            stage = SETUP_CONTINUE;
        else if (!strcmp(argv[2], "retry"))
            stage = SETUP_RETRY;
        else if (!strcmp(argv[2], "busy"))
            stage = SETUP_BUSY;
        else
            return 1;
        if (!screen_open())
            return 1;
        // Leave the frame visible through partition changes and until handoff.
        return !screen_setup(stage);
    }
    // Preview consumes test input records without opening hardware or running commands.
    const bool preview_power = argc == 3 && !strcmp(argv[1], "--preview-power");
    const bool preview = preview_power || (argc == 3 && !strcmp(argv[1], "--preview"));
    const bool quick_power = preview_power || (argc == 2 && !strcmp(argv[1], "--power-from-launcher"));
    const bool from_launcher = quick_power || (argc == 2 && !strcmp(argv[1], "--from-launcher"));
    if (argc != 1 && !preview && !from_launcher)
        return 2;

    int fd = preview ? open(argv[2], O_RDONLY | O_CLOEXEC) : keypad_open();
    if (fd < 0) {
        if (!from_launcher)
            screen_console(false);
        puts("\033[2J\033[H\n  FLIP\n\n  No keypad found. Retrying...");
        sleep(3);
        return 1;
    }

    bool autostart = !preview && autostart_enabled();
    unsigned saved_theme = preview ? 0 : theme_load();
    unsigned candidate = saved_theme;
    screen_set_theme(saved_theme);
    if (!preview && !screen_open() && !from_launcher)
        screen_console(false);
    unsigned selected = quick_power ? SETTING_SHUTDOWN : SETTING_THEME;
    bool usb = false, choosing_theme = false, display = false, sound = false;
    int guide_page = -1, volume = -1;
    int level = 0, max = 0, saved_light = 0;
    unsigned usb_choice = 0;
    const char *usb_status = "Serial requires a trusted host.";
    bool confirm = quick_power, proceed = false, dropped = false, return_home = false;
    draw(selected, confirm, proceed, autostart);
    int hidden_level = -1, held_brightness = 0;
    long long brightness_deadline = 0;
    for (;;) {
        struct flip_event event;
        bool repeat_brightness = false;
        // The V90 keypad sends press/release, not hold repeats.
        if (held_brightness) {
            long long now = brightness_now_ms();
            int timeout = now >= 0 && now < brightness_deadline
                ? (int)(brightness_deadline - now) : 0;
            struct pollfd input = { .fd = fd, .events = POLLIN };
            int ready = poll(&input, 1, timeout);
            if (ready < 0 && errno == EINTR)
                continue;
            if (ready < 0)
                break;
            if (!ready && now >= 0) {
                event = (struct flip_event){ .type = EV_KEY, .code = held_brightness, .value = 1 };
                repeat_brightness = true;
            } else if (now < 0) {
                held_brightness = 0;
            }
        }
        if (!repeat_brightness) {
            ssize_t size = read(fd, &event, sizeof(event));
            if (size < 0 && errno == EINTR)
                continue;
            if (size != (ssize_t)sizeof(event))
                break;
        }
        if ((event.type == EV_KEY && event.value == 0 && event.code == held_brightness) ||
            (event.type == EV_SYN && event.code == SYN_DROPPED))
            held_brightness = 0;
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
            held_brightness = 0;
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

        if (guide_page >= 0) {
            if (event.code == KEY_LEFTCTRL) {
                guide_page = -1;
                draw(selected, confirm, proceed, autostart);
            } else if (event.code == KEY_LEFT || event.code == KEY_RIGHT) {
                guide_page = event.code == KEY_RIGHT;
                draw_guide((unsigned)guide_page, preview);
            }
            continue;
        }

        if (sound) {
            if (event.code == KEY_LEFTCTRL) {
                sound = false;
                draw(selected, confirm, proceed, autostart);
            } else if (volume >= 0 && (event.code == KEY_LEFT || event.code == KEY_RIGHT)) {
                int next = volume + (event.code == KEY_RIGHT ? SOUND_STEP : -SOUND_STEP);
                if (next >= 0 && next <= SOUND_MAX) {
                    if (preview || sound_apply(next)) {
                        volume = next;
                        if (preview)
                            printf("volume %d\n", volume);
                        else
                            draw_sound(volume, sound_save(volume)
                                ? "Use the wheel for fine control." : "Not saved. Check DATA.");
                    } else {
                        volume = sound_level();
                        draw_sound(volume, "Volume change failed");
                    }
                }
            }
            continue;
        }

        if (display) {
            if (event.code == KEY_LEFTCTRL) {
                held_brightness = 0;
                if (!preview && level > 0 && level != saved_light && !save_number("brightness", level)) {
                    screen_status("Not saved", "Check DATA and turn off MTP");
                    sleep(1);
                }
                display = false;
                draw(selected, confirm, proceed, autostart);
            } else if (max > 0 && (event.code == KEY_LEFT || event.code == KEY_RIGHT)) {
                int next = level + (event.code == KEY_RIGHT ? 1 : -1);
                if (next < 1 || next > max || (!preview && !screen_set_light(next))) {
                    held_brightness = 0;
                    continue;
                }
                level = next;
                if (preview) {
                    printf("brightness %d\n", level * 100 / max);
                    fflush(stdout);
                } else {
                    screen_display(level * 100 / max);
                }
                long long now = brightness_now_ms();
                held_brightness = now < 0 ? 0 : event.code;
                brightness_deadline = now + (repeat_brightness ? HOLD_REPEAT_MS : HOLD_DELAY_MS);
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
                draw(selected, confirm, proceed, autostart);
            } else {
                draw_theme(candidate, saved_theme, false, preview);
            }
            continue;
        }

        if (usb) {
            if (event.code == KEY_LEFTCTRL) {
                usb = false;
                draw(selected, confirm, proceed, autostart);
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
                    "Serial on. Check your computer.",
                    "MTP on. Check your computer.",
                    "USB off", "USB log saved"
                };
                if (preview) {
                    puts(commands[usb_choice]);
                } else {
                    draw_usb(usb_choice, "Working...");
                    usb_status = system(commands[usb_choice]) == 0
                        ? ready[usb_choice] : "Failed. Check the USB log.";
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
            if (from_launcher && (!confirm || quick_power)) {
                return_home = true;
                goto done;
            }
            confirm = false;
            proceed = false;
            break;
        case KEY_LEFTALT: // Physical A, Miyoo layout 1.
            if (!confirm && selected == SETTING_AUTOSTART) {
                if (preview || save_number("autostart", !autostart)) autostart = !autostart;
                else {
                    screen_status("Not saved", "Check DATA and turn off MTP");
                    sleep(1);
                }
                break;
            }
            if (!confirm && selected == SETTING_THEME) {
                candidate = saved_theme;
                choosing_theme = true;
                draw_theme(candidate, saved_theme, false, preview);
                continue;
            }
            if (!confirm && selected == SETTING_DISPLAY) {
                display = true;
                max = preview ? BRIGHTNESS_STEPS : screen_light(true);
                saved_light = level = preview ? 12 : screen_light(false);
                if (level <= 0 || level > max)
                    max = -1;
                screen_display(max > 0 ? level * 100 / max : -1);
                continue;
            }
            if (!confirm && selected == SETTING_SOUND) {
                sound = true;
                volume = preview ? SOUND_DEFAULT : sound_level();
                draw_sound(volume, volume < 0
                    ? "Mixer unavailable" : "Use the wheel for fine control.");
                continue;
            }
            if (!confirm && selected == SETTING_HELP) {
                guide_page = 0;
                draw_guide((unsigned)guide_page, preview);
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
                if (quick_power) {
                    return_home = true;
                    goto done;
                }
                confirm = false;
            } else {
                const char *action = selected == SETTING_SHUTDOWN ? "poweroff" : "reboot";
                if (!screen_status(selected == SETTING_SHUTDOWN ? "Shutting down" : "Restarting",
                                   selected == SETTING_SHUTDOWN ? "Switch off when dark" : "Back in a moment")) {
                    printf("\033[2J\033[H\n  FLIP\n\n");
                    puts(selected == SETTING_SHUTDOWN ? "  Shutting down...\n  Switch OFF when the screen goes dark."
                                  : "  Restarting...");
                    fflush(stdout);
                }
                if (preview) {
                    puts(action);
                    close(fd);
                    return 0;
                }
                bool shutdown = selected == SETTING_SHUTDOWN;
                // The shutdown hook also runs on reboot, so mark only actual poweroff.
                int marker = shutdown ? open(POWEROFF_MARKER,
                    O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600) : -1;
                if (marker >= 0)
                    close(marker);
                if ((!shutdown || marker >= 0) && system(shutdown ? "/bin/poweroff" : "/bin/reboot") == 0) {
                    // PID 1 completes shutdown; don't let it respawn the menu.
                    for (;;)
                        pause();
                }
                if (marker >= 0)
                    unlink(POWEROFF_MARKER);
                if (!screen_status("Power", "Request failed"))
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
        draw(selected, confirm, proceed, autostart);
    }
done:
    if (hidden_level > 0)
        screen_set_light(hidden_level);
    screen_close();
    close(fd);
    return preview || return_home ? 0 : 1;
}
