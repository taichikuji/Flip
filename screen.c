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
enum { INK = 0x182720, MUTED = 0x485b50,
       WHITE = 0xfaf9e9, CITRUS = 0xd9ec86 };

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

static const unsigned char exclamation[7] = {4,4,4,4,4,0,4};

static void text(unsigned x, unsigned y, const char *s, unsigned scale, uint32_t c)
{
    for (; *s; ++s, x += 6 * scale) {
        const unsigned char *glyph = *s >= 'A' && *s <= 'Z' ? font[*s - 'A']
                                   : *s >= '0' && *s <= '9' ? digits[*s - '0']
                                   : *s == '!' ? exclamation : NULL;
        if (!glyph)
            continue;
        for (unsigned row = 0; row < 7; ++row)
            for (unsigned col = 0; col < 5; ++col)
                if (glyph[row] & (16u >> col))
                    rect(x + col * scale, y + row * scale, scale, scale, c);
    }
}

static void flip_header(void)
{
    rect(0, 0, WIDTH, HEIGHT, INK);
    rect(12, 14, 4, 18, CITRUS);
    text(24, 16, "FLIP", 2, WHITE);
    rect(12, 42, 296, 1, MUTED);
}

static void frame(const char *section)
{
    flip_header();
    text(18, 57, section, 2, CITRUS);
}

// Keep controls in the same place across Home, Settings and first boot.
static void footer(const char *left, const char *middle, const char *right)
{
    rect(12, 207, 296, 1, MUTED);
    if (left)
        text(14, 220, left, 1, WHITE);
    if (middle)
        text(112, 220, middle, 1, WHITE);
    if (right)
        text(306 - strlen(right) * 6, 220, right, 1, WHITE);
}

static void row(unsigned y, unsigned h, const char *label, bool active)
{
    rect(16, y, 288, h, active ? CITRUS : MUTED);
    if (active) {
        for (unsigned i = 0; i < 6; ++i)
            rect(27 + i, y + (h - 12) / 2 + i, 2, 12 - i * 2, INK);
    }
    text(44, y + (h - 14) / 2, label, 2, active ? INK : WHITE);
}

static void render_menu(unsigned selected, bool confirming, bool proceed, int mv)
{
    frame(confirming ? (selected == 2 ? "SHUT DOWN" : "RESTART") : "SETTINGS");
    if (confirming) {
        row(99, 41, "CANCEL", !proceed);
        row(149, 41, "CONFIRM", proceed);
    } else {
        row(89, 31, "USB TOOLS", selected == 0);
        row(129, 31, "RESTART", selected == 1);
        row(169, 31, "SHUT DOWN", selected == 2);
        char charge[24];
        if (mv >= 0)
            snprintf(charge, sizeof(charge), "BAT %d MV", mv);
        else
            snprintf(charge, sizeof(charge), "BAT UNKNOWN");
        text(222, 61, charge, 1, WHITE);
    }
    footer("A SELECT", "B BACK", "UP DOWN MOVE");
}

static void render_usb(unsigned selected, const char *status)
{
    frame("USB TOOLS");
    row(90, 26, "SERIAL CONSOLE", selected == 0);
    row(119, 26, "FILE TRANSFER", selected == 1);
    row(148, 26, "USB OFF", selected == 2);
    row(177, 26, "SAVE USB LOG", selected == 3);
    text(18, 77, status, 1, WHITE);
    footer("A SELECT", "B BACK", "UP DOWN MOVE");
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

// Deliberate pixel silhouettes, legible at the V90's native resolution.
static const unsigned char icons[3][9] = {
    {0x08,0x2a,0x3e,0x63,0xe3,0x63,0x3e,0x2a,0x08}, // gear
    {0x00,0x7f,0x41,0x49,0x55,0x41,0x7f,0x08,0x1c}, // display
    {0x00,0x77,0x55,0x77,0x00,0x77,0x55,0x77,0x00}, // apps
};
static void render_launcher(unsigned selected, bool opened, int percent, int charge, bool charging)
{
    static const char *const labels[] = {"SETTINGS", "DISPLAY", "APPS"};
    flip_header();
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
    footer(opened ? "B BACK" : "A OPEN", NULL,
           opened && selected == 1 ? "LEFT RIGHT ADJUST" : "CENTER SCREEN ON OFF");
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
    rect(12, 212, 296, 24, INK);
    footer("A RUN", "B BACK", "LEFT RIGHT BROWSE");
    present();
}

static void welcome_handheld(void)
{
    // Pixel silhouette of the V90 clamshell, drawn at native resolution.
    rect(204, 70, 91, 62, CITRUS);
    rect(213, 78, 73, 43, INK);
    rect(219, 84, 61, 31, MUTED);
    text(227, 93, "FLIP", 2, WHITE);
    rect(211, 132, 77, 5, MUTED);
    rect(204, 137, 91, 47, CITRUS);
    rect(222, 146, 6, 17, INK);
    rect(216, 152, 18, 5, INK);
    rect(267, 148, 6, 6, INK);
    rect(278, 156, 6, 6, INK);
    rect(242, 172, 9, 3, INK);
    rect(256, 172, 9, 3, INK);
}

static void render_welcome(unsigned page)
{
    static const char *const section[] = {"FIRST BOOT", "THE CONTROLS", "YOUR HOME", "SD CARD SETUP"};
    frame(section[page]);
    for (unsigned i = 0; i < WELCOME_PAGES; ++i)
        rect(259 + i * 12, 20, 7, 7, i == page ? CITRUS : MUTED);
    switch (page) {
    case 0:
        text(18, 92, "HELLO!", 3, CITRUS);
        text(18, 126, "WELCOME TO FLIP", 2, WHITE);
        text(18, 160, "A NEW HOME FOR YOUR V90", 1, WHITE);
        welcome_handheld();
        break;
    case 1:
        text(18, 94, "D PAD    CHOOSE A TILE", 2, WHITE);
        text(18, 122, "A OPEN   B GO BACK", 2, WHITE);
        text(18, 150, "CENTER   SCREEN ON OFF", 2, WHITE);
        text(18, 178, "THE V90 STAYS ON WHEN THE SCREEN IS OFF", 1, CITRUS);
        break;
    case 2:
        text(18, 94, "SETTINGS", 2, CITRUS);
        text(139, 98, "USB AND POWER TOOLS", 1, WHITE);
        text(18, 126, "DISPLAY", 2, CITRUS);
        text(139, 130, "ADJUST BRIGHTNESS", 1, WHITE);
        text(18, 158, "APPS", 2, CITRUS);
        text(139, 162, "RUN YOUR SD CARD SHORTCUTS", 1, WHITE);
        break;
    case 3:
        text(18, 91, "MAKE ROOM FOR FILES", 2, WHITE);
        text(18, 118, "FLIP USES THE FREE SPACE ON YOUR SD CARD", 1, WHITE);
        text(18, 143, "IT WILL RESTART ONCE", 2, CITRUS);
        text(18, 173, "KEEP THE POWER ON UNTIL HOME APPEARS", 1, WHITE);
        break;
    }
    footer(page == WELCOME_PAGES - 1 ? "A SET UP SD CARD" : "A CONTINUE",
           NULL, page ? "B BACK" : NULL);
}

bool screen_welcome(unsigned page)
{
    if (!fb || page >= WELCOME_PAGES)
        return false;
    render_welcome(page);
    return present();
}

static void render_setup(bool formatting)
{
    frame("SD CARD SETUP");
    text(20, 105, formatting ? "CREATING FLIPDATA" : "ADDING SPACE FOR FILES", 2, WHITE);
    text(20, 140, formatting ? "MUSIC  ROMS  APPS" : "FLIP WILL RESTART ONCE", 2, WHITE);
    footer("KEEP THE V90 SWITCHED ON", NULL, NULL);
}

bool screen_setup(bool formatting)
{
    if (!fb)
        return false;
    render_setup(formatting);
    return present();
}

bool screen_status(const char *title, const char *line)
{
    if (!fb)
        return false;
    frame(title);
    text(20, 117, line, 2, WHITE);
    return present();
}

int screen_preview(const char *state, const char *path)
{
    if (!strcmp(state, "settings"))
        render_menu(0, false, false, 3780);
    else if (!strcmp(state, "restart"))
        render_menu(1, false, false, -1);
    else if (!strcmp(state, "shutdown"))
        render_menu(2, false, false, -1);
    else if (!strcmp(state, "usb"))
        render_usb(0, "SERIAL TRUSTED HOST ONLY");
    else if (!strcmp(state, "home"))
        render_launcher(0, false, 60, 75, false);
    else if (!strcmp(state, "home-display"))
        render_launcher(1, true, 60, -1, false);
    else if (!strncmp(state, "welcome-", 8) && strlen(state) == 9 &&
             state[8] >= '1' && state[8] - '1' < WELCOME_PAGES)
        render_welcome((unsigned)(state[8] - '1'));
    else if (!strcmp(state, "setup-prepare"))
        render_setup(false);
    else if (!strcmp(state, "setup-format"))
        render_setup(true);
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
