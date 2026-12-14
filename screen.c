#include "screen.h"

#include <fcntl.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

enum { WIDTH = 320, HEIGHT = 240 };
enum { INK = 0x182720, MUTED = 0x485b50, PAPER = 0xf0f0dc,
       WHITE = 0xfaf9e9, LINE = 0xc6ceba, CITRUS = 0xd9ec86 };

// Compose once in RGB for both the physical framebuffer and host-side previews.
static uint32_t pixels[HEIGHT][WIDTH];
static int fd = -1;
static unsigned char *fb;
static struct fb_var_screeninfo var;
static struct fb_fix_screeninfo fix;
static bool graphics;

static const unsigned char font[26][7] = {
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30},
    {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30},
    {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17},
    {31,4,4,4,4,4,31}, {7,2,2,2,18,18,12},
    {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17},
    {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
    {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14}, {17,17,17,17,17,10,4},
    {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
};
static const unsigned char digits[10][7] = {
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
    {14,17,1,2,4,8,31},   {30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2},   {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14},
};

static void rect(unsigned x, unsigned y, unsigned w, unsigned h, uint32_t c)
{
    for (unsigned j = y; j < y + h && j < HEIGHT; ++j)
        for (unsigned i = x; i < x + w && i < WIDTH; ++i)
            pixels[j][i] = c;
}

static void text(unsigned x, unsigned y, const char *s, unsigned scale, uint32_t c)
{
    for (; *s; ++s, x += 6 * scale) {
        const unsigned char *glyph = *s >= 'A' && *s <= 'Z' ? font[*s - 'A']
                                   : *s >= '0' && *s <= '9' ? digits[*s - '0'] : NULL;
        if (!glyph)
            continue;
        for (unsigned row = 0; row < 7; ++row)
            for (unsigned col = 0; col < 5; ++col)
                if (glyph[row] & (16u >> col))
                    rect(x + col * scale, y + row * scale, scale, scale, c);
    }
}

static void frame(const char *section)
{
    rect(0, 0, WIDTH, HEIGHT, PAPER);
    rect(0, 0, WIDTH, 56, INK);
    rect(16, 16, 4, 24, CITRUS);
    text(32, 17, "FLIP", 3, WHITE);
    text(265, 22, "DEV9", 2, CITRUS);
    rect(0, 56, WIDTH, 2, CITRUS);
    text(20, 72, section, 2, MUTED);
}

static void row(unsigned y, unsigned h, const char *label, bool active)
{
    rect(16, y, 288, h, active ? INK : LINE);
    rect(17, y + 1, 286, h - 2, active ? CITRUS : WHITE);
    if (active) {
        rect(17, y + 1, 5, h - 2, INK);
        for (unsigned i = 0; i < 6; ++i)
            rect(29 + i, y + (h - 12) / 2 + i, 2, 12 - i * 2, INK);
    }
    text(50, y + (h - 14) / 2, label, 2, INK);
}

static void render_menu(unsigned selected, bool confirming, bool proceed, int mv)
{
    frame(confirming ? (selected == 2 ? "SHUT DOWN" : "RESTART") : "SYSTEM");
    if (confirming) {
        row(99, 41, "CANCEL", !proceed);
        row(149, 41, "CONFIRM", proceed);
    } else {
        row(90, 26, "TEST AUDIO", selected == 0);
        row(119, 26, "RESTART", selected == 1);
        row(148, 26, "SHUT DOWN", selected == 2);
        row(177, 26, "USB TOOLS", selected == 3);
        char charge[24];
        if (mv >= 0)
            snprintf(charge, sizeof(charge), "BAT %d MV", mv);
        else
            snprintf(charge, sizeof(charge), "BAT UNKNOWN");
        text(222, 75, charge, 1, MUTED);
    }
    rect(16, 207, 288, 1, LINE);
    text(20, 218, "A SELECT", 1, INK);
    if (confirming)
        text(112, 218, "B BACK", 1, INK);
    text(218, 218, "UP DOWN MOVE", 1, INK);
}

static void render_audio(int volume, const char *status)
{
    frame("TEST AUDIO");
    if (volume >= 0) {
        char label[32];
        snprintf(label, sizeof(label), "VOLUME %d OF 10", volume);
        text(20, 103, label, 2, INK);
        text(221, 110, "STOCK 7", 1, MUTED);
        for (int step = 0; step < 10; ++step)
            rect(20 + 28 * step, 132, 24, 16, step < volume ? CITRUS : LINE);
    }
    text(20, 172, status, 2, INK);
    rect(16, 207, 288, 1, LINE);
    text(20, 218, "A PLAY", 1, INK);
    text(86, 218, "B BACK", 1, INK);
    text(194, 218, "LEFT RIGHT VOLUME", 1, INK);
}

static void render_usb(unsigned selected, const char *status)
{
    frame("USB TOOLS");
    row(90, 26, "SERIAL CONSOLE", selected == 0);
    row(119, 26, "FILE TRANSFER", selected == 1);
    row(148, 26, "USB OFF", selected == 2);
    row(177, 26, "SAVE USB LOG", selected == 3);
    text(18, 207, status, 1, INK);
    text(18, 223, "A SELECT   B BACK   UP DOWN MOVE", 1, MUTED);
}

static bool component(const struct fb_bitfield *bit)
{
    return bit->length > 0 && bit->length <= 8 && !bit->msb_right
        && bit->offset + bit->length <= var.bits_per_pixel;
}

static uint32_t pack(unsigned c, const struct fb_bitfield *bit)
{
    return ((c * ((1u << bit->length) - 1) + 127) / 255) << bit->offset;
}

static bool present(void)
{
    if (!fb)
        return false;
    const unsigned bytes = var.bits_per_pixel / 8;
    for (unsigned y = 0; y < HEIGHT; ++y) {
        unsigned char *dst = fb + (y + var.yoffset) * fix.line_length
                                + var.xoffset * bytes;
        for (unsigned x = 0; x < WIDTH; ++x) {
            uint32_t c = pixels[y][x];
            uint32_t native = pack(c >> 16, &var.red)
                            | pack((c >> 8) & 255, &var.green)
                            | pack(c & 255, &var.blue);
            for (unsigned b = 0; b < bytes; ++b)
                *dst++ = (unsigned char)(native >> (8 * b));
        }
    }
    return true;
}

void screen_close(void)
{
    if (graphics) {
        ioctl(STDIN_FILENO, KDSETMODE, KD_TEXT);
        graphics = false;
    }
    if (fb) {
        munmap(fb, fix.smem_len);
        fb = NULL;
    }
    if (fd >= 0) {
        close(fd);
        fd = -1;
    }
}

bool screen_open(void)
{
    fd = open("/dev/fb0", O_RDWR | O_CLOEXEC);
    if (fd < 0)
        return false;
    if (ioctl(fd, FBIOGET_FSCREENINFO, &fix) < 0
        || ioctl(fd, FBIOGET_VSCREENINFO, &var) < 0
        || var.xres != WIDTH || var.yres != HEIGHT
        || fix.type != FB_TYPE_PACKED_PIXELS || fix.visual != FB_VISUAL_TRUECOLOR
        || (var.bits_per_pixel != 16 && var.bits_per_pixel != 24 && var.bits_per_pixel != 32)
        || !component(&var.red) || !component(&var.green) || !component(&var.blue))
        goto fail;
    // Use driver offsets and stride; memory is not necessarily a packed 320×240 frame.
    const unsigned bytes = var.bits_per_pixel / 8;
    const uint64_t stride_end = ((uint64_t)var.xoffset + WIDTH) * bytes;
    const uint64_t required = ((uint64_t)var.yoffset + HEIGHT - 1) * fix.line_length
                              + stride_end;
    if (stride_end > fix.line_length || required > fix.smem_len)
        goto fail;
    void *map = mmap(NULL, fix.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (map == MAP_FAILED)
        goto fail;
    fb = map;
    if (ioctl(STDIN_FILENO, KDSETMODE, KD_GRAPHICS) < 0)
        goto fail;
    graphics = true;
    return true;
fail:
    screen_close();
    return false;
}

bool screen_menu(unsigned selected, bool confirming, bool proceed, int mv)
{
    if (!fb)
        return false;
    render_menu(selected, confirming, proceed, mv);
    return present();
}

bool screen_usb(unsigned selected, const char *status)
{
    if (!fb)
        return false;
    render_usb(selected, status);
    return present();
}

bool screen_audio(int volume, const char *status)
{
    if (!fb)
        return false;
    render_audio(volume, status);
    return present();
}

// Deliberate pixel silhouettes, legible at the V90's native resolution.
static const unsigned char icons[3][9] = {
    {0x08,0x2a,0x3e,0x63,0xe3,0x63,0x3e,0x2a,0x08}, // gear
    {0x00,0x7f,0x41,0x49,0x55,0x41,0x7f,0x08,0x1c}, // display
    {0x00,0x77,0x55,0x77,0x00,0x77,0x55,0x77,0x00}, // apps
};
static void render_launcher(unsigned selected, bool opened, int percent, int charge, bool charging)
{
    static const char *const labels[] = {"SETTINGS", "DISPLAY", "APPS"};
    rect(0, 0, WIDTH, HEIGHT, INK);
    rect(12, 14, 4, 18, CITRUS);
    text(24, 16, "FLIP", 2, WHITE);
    rect(244, 16, 23, 12, WHITE);
    rect(245, 17, 21, 10, INK);
    rect(267, 19, 2, 6, WHITE);
    if (charge > 0)
        rect(247, 19, ((unsigned)charge * 17 + 99) / 100, 6, CITRUS);
    if (charging) {
        rect(236, 16, 3, 5, CITRUS);
        rect(233, 21, 6, 2, CITRUS);
        rect(233, 23, 3, 5, CITRUS);
    }
    if (charge >= 0) {
        char label[8];
        snprintf(label, sizeof(label), "%d", charge);
        text(274, 19, label, 1, WHITE);
        const unsigned x = 274 + strlen(label) * 6;
        rect(x, 19, 2, 2, WHITE);
        rect(x + 3, 20, 1, 2, WHITE);
        rect(x + 2, 22, 1, 1, WHITE);
        rect(x + 1, 23, 1, 2, WHITE);
        rect(x + 3, 24, 2, 2, WHITE);
    } else {
        rect(247, 21, 13, 2, MUTED);
    }
    rect(12, 42, 296, 1, MUTED);
    if (!opened) {
        for (unsigned tile = 0; tile < 3; ++tile) {
            unsigned size = tile == selected ? 4 : 3;
            unsigned x = 56 + tile * 104, y = 110;
            unsigned tile_width = tile == selected ? 86 : 68;
            rect(x - tile_width / 2, y - tile_width / 2, tile_width, tile_width,
                tile == selected ? CITRUS : MUTED);
            for (unsigned row = 0; row < 9; ++row)
                for (unsigned col = 0; col < 7; ++col)
                    if (icons[tile][row] & (1u << (6 - col)))
                        rect(x - 3 * size + col * size, y - 4 * size + row * size,
                            size, size, tile == selected ? INK : WHITE);
        }
        const char *label = labels[selected];
        text((WIDTH - strlen(label) * 12) / 2, 170, label, 2, CITRUS);
    } else {
        const char *label = labels[selected];
        text((WIDTH - strlen(label) * 12) / 2, 68, label, 2, CITRUS);
        if (selected == 1 && percent >= 0) {
            for (unsigned i = 0; i < 5; ++i)
                rect(62 + i * 40, 115, 36, 16,
                    (i + 1) * 20 <= (unsigned)percent + 3 ? CITRUS : MUTED);
            char description[32];
            snprintf(description, sizeof(description), "LEVEL %d OF 100", percent);
            text((WIDTH - strlen(description) * 6) / 2, 145, description, 1, WHITE);
        } else {
            const char *line = selected == 1 ? "BACKLIGHT UNAVAILABLE" : "NO APPS INSTALLED";
            text((WIDTH - strlen(line) * 12) / 2, 116, line, 2, WHITE);
        }
    }
    rect(12, 207, 296, 1, MUTED);
    text(14, 220, opened ? "B BACK" : "A OPEN", 1, WHITE);
    text(112, 220, opened && selected == 1 ? "LEFT RIGHT ADJUST" : "HOME SCREEN ON OFF", 1, WHITE);
}

bool screen_launcher(unsigned selected, bool opened, int percent, int charge, bool charging)
{
    if (!fb)
        return false;
    render_launcher(selected, opened, percent, charge, charging);
    return present();
}

#define BACKLIGHT "/sys/class/backlight/backlight/"

int screen_light(bool maximum)
{
    FILE *f = fopen(maximum ? BACKLIGHT "max_brightness" : BACKLIGHT "brightness", "r");
    if (!f)
        return -1;
    int level;
    bool valid = fscanf(f, "%d", &level) == 1 && level >= 0 && level <= 65535;
    fclose(f);
    return valid ? level : -1;
}

bool screen_set_light(int level)
{
    FILE *f = fopen(BACKLIGHT "brightness", "w");
    if (!f)
        return false;
    bool ok = fprintf(f, "%d\n", level) > 0;
    return fclose(f) == 0 && ok;
}

void screen_app(const char *name, size_t index, size_t count,
                int charge, bool charging, const char *info)
{
    if (!fb)
        return;
    render_launcher(2, true, -1, charge, charging);
    rect(12, 104, 296, 96, INK);
    char label[32], position[24];
    size_t len = strlen(name) - 3; // the scanner accepted a basename ending in .sh
    for (size_t i = 0; i < len; ++i)
        label[i] = name[i] >= 'a' && name[i] <= 'z' ? name[i] - 'a' + 'A' :
                   name[i] == '-' || name[i] == '_' ? ' ' : name[i];
    label[len] = '\0';
    snprintf(position, sizeof(position), "%u OF %u", (unsigned)index, (unsigned)count);
    text((WIDTH - len * 12) / 2, 110, label, 2, WHITE);
    text(18, 152, position, 1, CITRUS);
    text(18, 178, info, 1, WHITE);
    rect(105, 212, 203, 24, INK);
    text(112, 220, "LEFT RIGHT BROWSE", 1, WHITE);
    present();
}

bool screen_status(const char *title, const char *line)
{
    if (!fb)
        return false;
    frame(title);
    text(20, 117, line, 2, INK);
    return present();
}

int screen_preview(const char *state, const char *path)
{
    if (!strcmp(state, "audio"))
        render_menu(0, false, false, 3780);
    else if (!strcmp(state, "restart"))
        render_menu(1, false, false, -1);
    else if (!strcmp(state, "shutdown"))
        render_menu(2, false, false, -1);
    else if (!strcmp(state, "audio-test"))
        render_audio(5, "START WITH WHEEL LOW");
    else if (!strcmp(state, "usb"))
        render_usb(0, "SERIAL TRUSTED HOST ONLY");
    else if (!strcmp(state, "home"))
        render_launcher(0, false, 60, 75, false);
    else if (!strcmp(state, "home-display"))
        render_launcher(1, true, 60, -1, false);
    else if (!strcmp(state, "confirm"))
        render_menu(2, true, true, -1);
    else
        return 2;

    FILE *f = fopen(path, "wb");
    if (!f)
        return 1;
    fprintf(f, "P6\n%d %d\n255\n", WIDTH, HEIGHT);
    for (unsigned y = 0; y < HEIGHT; ++y)
        for (unsigned x = 0; x < WIDTH; ++x) {
            uint32_t c = pixels[y][x];
            unsigned char rgb[3] = {c >> 16, c >> 8, c};
            fwrite(rgb, 1, sizeof(rgb), f);
        }
    return fclose(f) != 0;
}
