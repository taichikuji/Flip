/* Fake framebuffer and VT to exercise the real graphical handoff. */
#include "../src/screen.h"
#include "../src/keypad.h"

#include <assert.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static _Alignas(2) unsigned char framebuffer[320 * 240 * 4];
static unsigned bytes = 2, padding, offset;
static int mode = KD_TEXT;
static int text_switches, maps, unmaps;

int __wrap_open(const char *path, int flags, ...)
{
    assert(!strcmp(path, "/dev/fb0"));
    assert(flags & O_CLOEXEC);
    return 3;
}

int __wrap_ioctl(int device, unsigned long request, ...)
{
    va_list args;
    va_start(args, request);
    switch (request) {
    case FBIOGET_FSCREENINFO:
        assert(device == 3);
        *va_arg(args, struct fb_fix_screeninfo *) = (struct fb_fix_screeninfo){
            .type = FB_TYPE_PACKED_PIXELS, .visual = FB_VISUAL_TRUECOLOR,
            .line_length = 320 * bytes + padding, .smem_len = sizeof framebuffer,
        };
        break;
    case FBIOGET_VSCREENINFO: {
        assert(device == 3);
        struct fb_var_screeninfo *v = va_arg(args, struct fb_var_screeninfo *);
        *v = (struct fb_var_screeninfo){
            .xres = 320, .yres = 240, .xoffset = offset, .yoffset = offset, .bits_per_pixel = bytes * 8,
            .red = {11, 5, 0}, .green = {5, 6, 0}, .blue = {0, 5, 0},
        };
        if (bytes != 2) {
            // RGB888 and XRGB8888 use the same three low bytes.
            v->red = (struct fb_bitfield){16, 8, 0};
            v->green = (struct fb_bitfield){8, 8, 0};
            v->blue = (struct fb_bitfield){0, 8, 0};
        }
        break;
    }
    case KDSETMODE:
        assert(device == 0);
        mode = va_arg(args, int);
        if (mode == KD_TEXT) {
            text_switches++;
            memset(framebuffer, 0, sizeof framebuffer);  // Simulate fbcon repaint.
        }
        break;
    default:
        assert(!"unexpected ioctl");
    }
    va_end(args);
    return 0;
}

void *__wrap_mmap(void *address, size_t length, int prot, int flags, int fd, long offset)
{
    (void)prot;
    (void)flags;
    assert(address == NULL && length == sizeof framebuffer && fd == 3 && offset == 0);
    maps++;
    return framebuffer;
}

int __wrap_munmap(void *address, size_t length)
{
    assert(address == framebuffer && length == sizeof framebuffer);
    unmaps++;
    return 0;
}

int __wrap_close(int fd)
{
    assert(fd == 3 || fd == 4);
    return 0;
}

int menu_main(int argc, char **argv);
static unsigned checkpoints, presses;

int keypad_open(void)
{
    return 4;
}

int __wrap_system(const char *command)
{
    assert(strstr(command, "/etc/flip-checkpoint") && strstr(command, "welcome frame 1 written"));
    assert(mode == KD_GRAPHICS && framebuffer[0] == 0 && framebuffer[1] == 0);
    assert(framebuffer[(67 * 320 + 240) * 2] != 0);  // V90 shell visible before A.
    assert(!presses);
    ++checkpoints;
    return 1;  // A failed log must not block confirmation.
}

ssize_t __wrap_read(int fd, void *data, size_t size)
{
    const unsigned keys[] = {KEY_LEFTALT, KEY_LEFTCTRL, KEY_LEFTALT,
                             KEY_LEFTALT, KEY_LEFTALT, KEY_LEFTALT};
    assert(fd == 4 && size == sizeof(struct flip_event) && checkpoints == 1);
    assert(presses < sizeof keys / sizeof keys[0]);
    *(struct flip_event *)data = (struct flip_event){.type = EV_KEY, .code = keys[presses++], .value = 1};
    return size;
}

int main(void)
{
    const char *log = "1\n2\n\n4\n5\n6\n7\n8\n9";
    assert(screen_app_scroll_max(APPS_RESULT, log) == 1);
    assert(screen_app_scroll_max(APPS_MANUAL, log) == 0);
    assert(screen_app_scroll_max(APPS_RESULT, "") == 0);
    char *args[] = {"flip-menu", "--welcome", NULL};
    assert(mode == KD_TEXT && menu_main(2, args) == 0);
    assert(presses == 6 && checkpoints == 1);
    screen_close();
    memset(framebuffer, 0, sizeof framebuffer);
    char *ready[] = {"flip-menu", "--setup-stage", "ready", NULL};
    assert(menu_main(3, ready) == 0);
    // The safe-to-switch-off footer is painted before the process exits.
    unsigned lit = 0;
    for (unsigned i = 216 * 320; i < 240 * 320; ++i)
        lit += framebuffer[2*i] != 0;
    assert(lit > 100);
    screen_close();
    puts("PASS: welcome writes before waiting for A and setup paints the safe footer");
    memset(framebuffer, 0xa5, sizeof framebuffer);
    assert(screen_open() && mode == KD_GRAPHICS && framebuffer[0] == 0xa5);
    assert(screen_status("APPS", "MUSIC"));
    // Default ink #000000 quantized to RGB565, little endian.
    assert(framebuffer[0] == 0 && framebuffer[1] == 0);
    unsigned pixel = framebuffer[0];
    screen_close();  // Launcher → Music.
    assert(mode == KD_GRAPHICS && framebuffer[0] == pixel);
    assert(screen_open());
    assert(screen_status("MUSIC", "NOW PLAYING"));
    pixel = framebuffer[0];
    screen_close();  // Music → launcher.
    assert(screen_open());
    assert(mode == KD_GRAPHICS && framebuffer[0] == pixel && text_switches == 0);
    screen_close();
    assert(__wrap_ioctl(0, KDSETMODE, KD_TEXT) == 0 && text_switches == 1);  // Explicit terminal only.
    assert(maps == 5 && unmaps == maps);
    // Odd pitch alternates aligned and unaligned RGB565 rows. Check every
    // pixel against a packed frame and keep the virtual-screen margins intact.
    static unsigned char packed[240][640];
    assert(screen_open() && screen_theme(2, 0, false));
    memcpy(packed, framebuffer, sizeof packed);
    screen_close();
    memset(framebuffer, 0xa5, sizeof framebuffer);
    padding = 5;
    offset = 1;
    assert(screen_open() && screen_theme(2, 0, false));
    for (unsigned y = 0; y < 240; ++y) {
        unsigned char *line = framebuffer + (y + 1) * 645 + 2;
        assert(!memcmp(line, packed[y], sizeof packed[y]));
        assert(line[-1] == 0xa5 && line[640] == 0xa5);
    }
    screen_close();
    padding = offset = 0;
    for (bytes = 3; bytes <= 4; ++bytes) {
        assert(screen_open() && screen_theme(2, 0, false));
        assert(!memcmp(framebuffer, "\x1a\x1c\x21\0", bytes));
        // The Flip Original swatch keeps the original accent under a different theme.
        assert(!memcmp(framebuffer + (69 * 320 + 280) * bytes, "\x86\xec\xd9\0", bytes));
        screen_close();
    }
    puts("PASS: built-in screen handoff never blanks the previous frame or exposes fbcon");
}
