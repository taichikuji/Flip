/* Built-in V90 tools menu. It is the only UI in dev8, not the future launcher. */
#include "screen.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdbool.h>
#include <poll.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

// ARM32 evdev uses 32-bit seconds and microseconds even with time64 libc.
struct flip_event {
    uint32_t seconds, microseconds;
    uint16_t type, code;
    int32_t value;
};
_Static_assert(sizeof(struct flip_event) == 16, "ARM32 evdev record size");

static int keypad(void)
{
    for (unsigned i = 0; i < 32; ++i) {
        char path[32], name[64] = {0};
        snprintf(path, sizeof(path), "/dev/input/event%u", i);
        int fd = open(path, O_RDONLY | O_CLOEXEC);
        if (fd < 0)
            continue;
        if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) >= 0
            && strcmp(name, "miyoo_keypad") == 0)
            return fd;
        close(fd);
    }
    return -1;
}

enum { AUDIO, RESTART, SHUTDOWN, USB, OPTION_COUNT };
static const char *const labels[] = {"Test audio", "Restart", "Shut down", "USB tools"};

static int battery_mv(void)
{
    // The pinned Miyoo driver reports mV here despite the usual Linux sysfs unit.
    FILE *f = fopen("/sys/class/power_supply/miyoo-battery/voltage_now", "r");
    if (!f)
        return -1;
    int mv = -1;
    char extra;
    if (fscanf(f, "%d %c", &mv, &extra) != 1 || mv < 2500 || mv > 5000)
        mv = -1;
    fclose(f);
    return mv;
}

static void draw(unsigned selected, bool confirm, bool proceed, int mv)
{
    if (screen_menu(selected, confirm, proceed, mv))
        return;
    printf("\033[2J\033[H\n  FLIP dev8\n  System menu\n");
    if (mv >= 0)
        printf("  Battery %d mV\n", mv);
    else
        puts("  Battery unknown");
    putchar('\n');
    if (confirm) {
        printf("  %s?\n\n  %s Cancel\n  %s Confirm\n\n",
            labels[selected], proceed ? " " : ">",
            proceed ? ">" : " ");
        printf("  Up/Down Move   A Select   B Back\n");
    } else {
        for (unsigned option = 0; option < OPTION_COUNT; ++option)
            printf("  %s %s\n", selected == option ? ">" : " ", labels[option]);
        putchar('\n');
        printf("  Up/Down Move   A Select\n");
    }
    fflush(stdout);
}

// These are the upstream Miyoo driver’s ARM32 mixer requests.
#define MIYOO_SND_SET_VOLUME _IOWR(0x100, 0, unsigned long)
#define MIYOO_SND_GET_VOLUME _IOWR(0x101, 0, unsigned long)
enum { START_VOLUME = 5, MAX_VOLUME = 10 };

static int read_volume(int fd)
{
    unsigned long level = MAX_VOLUME + 1;
    if (fd < 0 || ioctl(fd, MIYOO_SND_GET_VOLUME, &level) < 0 || level > MAX_VOLUME)
        return -1;
    return (int)level;
}

static int set_volume(int fd, int requested)
{
    if (fd < 0 || ioctl(fd, MIYOO_SND_SET_VOLUME, (unsigned long)requested) < 0)
        return -1;
    return read_volume(fd) == requested ? requested : -1;
}

static void draw_audio(int volume, const char *status)
{
    if (screen_audio(volume, status))
        return;
    printf("\033[2J\033[H\n  FLIP dev8\n\n  Test audio\n");
    if (volume >= 0)
        printf("  Software volume %d of 10 (MiyooCFW: 7)\n", volume);
    printf("  %s\n\n  Left/Right Volume   A Play   B Back\n", status);
    fflush(stdout);
}

enum { USB_SERIAL, USB_FILES, USB_OFF, USB_LOG, USB_COUNT };

static void draw_usb(unsigned selected, const char *status)
{
    if (screen_usb(selected, status))
        return;
    printf("\033[2J\033[H\n  FLIP dev8\n  USB tools\n  %s\n", status);
    static const char *const labels[] = {"Serial console", "File transfer", "USB off", "Save USB log"};
    for (unsigned i = 0; i < USB_COUNT; ++i)
        printf("  %s %s\n", i == selected ? ">" : " ", labels[i]);
    puts("  A Select   B Back   Up/Down Move");
    fflush(stdout);
}

int main(int argc, char **argv)
{
    if (argc == 4 && strcmp(argv[1], "--frame") == 0)
        return screen_preview(argv[2], argv[3]);
    // Preview consumes test input records without opening hardware or running commands.
    const bool preview = argc == 3 && strcmp(argv[1], "--preview") == 0;
    if (argc != 1 && !preview)
        return 2;

    int fd = preview ? open(argv[2], O_RDONLY | O_CLOEXEC) : keypad();
    if (fd < 0) {
        puts("\033[2J\033[H\n  FLIP dev8\n\n  No keypad found. Retrying...");
        sleep(3);
        return 1;
    }

    if (!preview)
        screen_open();
    unsigned selected = 0;
    int volume = -1, mixer = -1;
    bool audio = false, usb = false;
    unsigned usb_choice = 0;
    const char *usb_status = "SERIAL TRUSTED HOST ONLY";
    int mv = preview ? -1 : battery_mv();
    bool confirm = false, proceed = false, dropped = false;
    draw(selected, confirm, proceed, mv);
    for (;;) {
        if (!preview) {
            struct pollfd key = { .fd = fd, .events = POLLIN };
            int ready = poll(&key, 1, 10000);
            if (ready == 0) {
                int next = battery_mv();
                if (next != mv && !audio && !usb)
                    draw(selected, confirm, proceed, next);
                mv = next;
                continue;
            }
            if (ready < 0 && errno == EINTR)
                continue;
            if (ready < 0)
                break;
        }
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
        if (dropped || event.type != EV_KEY || event.value != 1)
            continue;

        if (usb) {
            if (event.code == KEY_LEFTCTRL) {
                usb = false;
                draw(selected, confirm, proceed, mv);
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

        if (audio) {
            switch (event.code) {
            case KEY_LEFTCTRL:
                audio = false;
                draw(selected, confirm, proceed, mv);
                break;
            case KEY_LEFT:
            case KEY_RIGHT: {
                if (volume < 0)
                    break;
                const int next = volume + (event.code == KEY_RIGHT ? 1 : -1);
                if (next >= 0 && next <= MAX_VOLUME) {
                    volume = preview ? next : set_volume(mixer, next);
                    draw_audio(volume, volume < 0 ? "MIXER UNAVAILABLE" : "START WITH WHEEL LOW");
                }
                break;
            }
            case KEY_LEFTALT: {
                if (volume < 0)
                    break;
                if (preview) {
                    printf("audio %d\n", volume);
                    break;
                }
                volume = read_volume(mixer);
                if (volume < 0) {
                    draw_audio(volume, "MIXER UNAVAILABLE");
                    break;
                }
                char command[32];
                snprintf(command, sizeof(command), "/etc/flip-audio %d", volume);
                draw_audio(volume, "PLAYING TONE");
                const bool sent = system(command) == 0;
                draw_audio(volume, sent ? "TONE SENT" : "CHECK AUDIO LOG");
                break;
            }
            }
            continue;
        }

        switch (event.code) {
        case KEY_UP:
        case KEY_DOWN:
            if (confirm)
                proceed = !proceed;
            else
                selected = (selected + (event.code == KEY_UP ? OPTION_COUNT - 1 : 1))
                           % OPTION_COUNT;
            break;
        case KEY_LEFTCTRL: // Physical B, Miyoo layout 1.
            confirm = false;
            proceed = false;
            break;
        case KEY_LEFTALT: // Physical A, Miyoo layout 1.
            if (!confirm && selected == AUDIO) {
                if (!preview && mixer < 0)
                    mixer = open("/dev/miyoo_snd", O_RDWR | O_CLOEXEC);
                if (volume < 0)
                    volume = preview ? START_VOLUME : set_volume(mixer, START_VOLUME);
                audio = true;
                draw_audio(volume, volume < 0 ? "MIXER UNAVAILABLE" : "START WITH WHEEL LOW");
                continue;
            } else if (!confirm && selected == USB) {
                usb = true;
                draw_usb(usb_choice, usb_status);
                continue;
            } else if (!confirm) {
                confirm = true;
                proceed = false;
            } else if (!proceed) {
                confirm = false;
            } else {
                const char *action = selected == SHUTDOWN ? "poweroff" : "reboot";
                if (!screen_status(selected == SHUTDOWN ? "SHUTTING DOWN" : "RESTARTING",
                                   selected == SHUTDOWN ? "WAIT 5S THEN SWITCH OFF" : "BACK IN A MOMENT")) {
                    printf("\033[2J\033[H\n  FLIP dev8\n\n");
                    puts(selected == SHUTDOWN ? "  Shutting down...\n  Wait 5 seconds, then switch OFF."
                                  : "  Restarting...");
                    fflush(stdout);
                }
                if (preview) {
                    puts(action);
                    close(fd);
                    return 0;
                }
                if (system(selected == SHUTDOWN ? "/bin/poweroff" : "/bin/reboot") == 0) {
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
        draw(selected, confirm, proceed, mv);
    }
    if (mixer >= 0)
        close(mixer);
    screen_close();
    close(fd);
    return preview ? 0 : 1;
}
