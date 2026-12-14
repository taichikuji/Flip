#include "screen.h"
#include "theme.h"
#include "battery.h"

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
static const struct flip_theme *palette = themes;
#define INK (palette->ink)
#define MUTED (palette->muted)
#define WHITE (palette->text)
#define CITRUS (palette->accent)

void screen_set_theme(unsigned index)
{
    palette = &themes[index < theme_count ? index : 0];
}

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
static const unsigned char question[7] = {14,17,1,2,4,0,4};

static void text(unsigned x, unsigned y, const char *s, unsigned scale, uint32_t c)
{
    for (; *s; ++s, x += 6 * scale) {
        const unsigned char *glyph = *s >= 'A' && *s <= 'Z' ? font[*s - 'A']
                                   : *s >= '0' && *s <= '9' ? digits[*s - '0']
                                   : *s == '!' ? exclamation : *s == '?' ? question : NULL;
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

static void render_menu(unsigned selected, bool confirming, bool proceed)
{
    frame(confirming ? (selected == 3 ? "SHUT DOWN" : "RESTART") : "SETTINGS");
    if (confirming) {
        row(99, 41, "CANCEL", !proceed);
        row(149, 41, "CONFIRM", proceed);
    } else {
        row(90, 26, "THEME", selected == 0);
        row(119, 26, "USB TOOLS", selected == 1);
        row(148, 26, "RESTART", selected == 2);
        row(177, 26, "SHUT DOWN", selected == 3);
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

static void render_theme(unsigned selected, unsigned saved, bool save_failed)
{
    screen_set_theme(selected);
    frame("THEME");
    char position[20];
    snprintf(position, sizeof(position), "%u OF %u", selected + 1, theme_count);
    text(306 - strlen(position) * 6, 61, position, 1, WHITE);
    if (save_failed)
        text(18, 77, "NOT SAVED  CHECK FLIPDATA", 1, WHITE);
    const unsigned start = selected - selected % THEME_ROWS;
    for (unsigned i = start; i < start + THEME_ROWS && i < theme_count; ++i) {
        const unsigned y = 90 + (i - start) * 29;
        row(y, 26, themes[i].label, i == selected);
        rect(274, y + 6, 18, 14, themes[i].ink);
        rect(277, y + 9, 12, 8, themes[i].accent);
        if (i == saved) {
            uint32_t color = i == selected ? INK : WHITE;
            rect(260, y + 11, 5, 5, color);
        }
    }
    footer("A APPLY", "B BACK", "LEFT RIGHT PAGE");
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

bool screen_menu(unsigned selected, bool confirming, bool proceed)
{
    if (!fb)
        return false;
    render_menu(selected, confirming, proceed);
    return present();
}

bool screen_usb(unsigned selected, const char *status)
{
    if (!fb)
        return false;
    render_usb(selected, status);
    return present();
}

bool screen_theme(unsigned selected, unsigned saved, bool save_failed)
{
    if (!fb)
        return false;
    render_theme(selected, saved, save_failed);
    return present();
}

// Deliberate pixel silhouettes, legible at the V90's native resolution.
static const unsigned char icons[3][9] = {
    {0x08,0x2a,0x3e,0x63,0xe3,0x63,0x3e,0x2a,0x08}, // gear
    {0x00,0x7f,0x41,0x49,0x55,0x41,0x7f,0x08,0x1c}, // display
    {0x00,0x77,0x55,0x77,0x00,0x77,0x55,0x77,0x00}, // apps
};
static void battery_icon(int bars, bool charging)
{
    rect(265, 16, 34, 13, WHITE);
    rect(266, 17, 32, 11, INK);
    rect(299, 20, 3, 5, WHITE);
    if (bars < 0) {
        text(279, 19, "?", 1, WHITE);
    } else {
        for (int i = 0; i < BATTERY_BARS; ++i)
            rect(268 + 6 * i, 19, 4, 7, i < bars ? CITRUS : MUTED);
    }

    if (charging) {
        rect(257, 16, 3, 5, CITRUS);
        rect(254, 21, 6, 2, CITRUS);
        rect(254, 23, 3, 5, CITRUS);
    } else if (bars == 0) {
        text(254, 19, "!", 1, CITRUS);
    }
}

static void render_launcher(unsigned selected, bool opened, int percent, int charge, bool charging)
{
    static const char *const labels[] = {"SETTINGS", "DISPLAY", "APPS"};
    flip_header();
    battery_icon(charge, charging);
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
    // Match the near-vertical front silhouette of the open V90 (66 × 120).
    const uint32_t edge = 0x9cad52, bezel = 0x2a382c;
    rect(223, 65, 58, 53, CITRUS);
    rect(219, 69, 66, 45, CITRUS);
    rect(224, 114, 56, 4, edge);
    rect(225, 72, 54, 39, INK);
    rect(228, 75, 48, 33, MUTED);
    text(240, 88, "FLIP", 1, WHITE);
    rect(240, 99, 23, 1, CITRUS);

    // Recessed hinge, equally tall lower shell, and real V90 control positions.
    rect(223, 118, 58, 8, edge);
    rect(235, 119, 34, 5, CITRUS);
    rect(219, 126, 66, 55, CITRUS);
    rect(223, 181, 58, 4, CITRUS);
    rect(223, 128, 58, 36, edge);
    rect(224, 129, 56, 34, CITRUS);
    rect(230, 134, 6, 18, INK);
    rect(224, 140, 18, 6, INK);
    rect(232, 141, 2, 4, MUTED);
    rect(249, 133, 4, 4, bezel);
    static const unsigned buttons[][2] = {{267,134},{261,140},{273,140},{267,146}};
    for (unsigned i = 0; i < sizeof(buttons) / sizeof(*buttons); ++i) {
        unsigned x = buttons[i][0], y = buttons[i][1];
        rect(x, y + 1, 5, 3, bezel);
        rect(x + 1, y, 3, 5, bezel);
    }
    rect(244, 154, 5, 2, bezel);
    rect(254, 154, 5, 2, bezel);
    rect(246, 152, 4, 2, bezel);
    rect(256, 152, 4, 2, bezel);

    for (unsigned y = 169; y < 179; y += 3)
        for (unsigned x = 225; x < 280; x += 3)
            rect(x, y, 1, 1, (x < 239 || x > 265) ? bezel : edge);
    rect(251, 174, 2, 2, WHITE);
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

static void render_setup(enum setup_stage stage)
{
    static const char *const headline[] = {
        "ADDING SPACE FOR FILES", "FORMATTING FLIPDATA",
        "FORMATTING FLIPDATA", "SD CARD READY",
    };
    static const char *const detail[] = {
        "ONE RESTART AFTER SETUP", "THEN HOME WILL OPEN",
        "THEN FLIP WILL RESTART", "RESTARTING FLIP",
    };
    frame("SD CARD SETUP");
    text(20, 105, headline[stage], 2, WHITE);
    text(20, 140, detail[stage], 2, CITRUS);
    footer("KEEP THE V90 SWITCHED ON", NULL, NULL);
}

bool screen_setup(enum setup_stage stage)
{
    if (!fb)
        return false;
    render_setup(stage);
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
        render_menu(0, false, false);
    else if (!strcmp(state, "restart"))
        render_menu(2, false, false);
    else if (!strcmp(state, "shutdown"))
        render_menu(3, false, false);
    else if (!strcmp(state, "usb"))
        render_usb(0, "SERIAL TRUSTED HOST ONLY");
    else if (!strcmp(state, "home"))
        render_launcher(0, false, 60, 4, false);
    else if (!strcmp(state, "home-empty"))
        render_launcher(0, false, 60, 0, false);
    else if (!strcmp(state, "home-unknown"))
        render_launcher(0, false, 60, -1, false);
    else if (!strcmp(state, "home-charging"))
        render_launcher(0, false, 60, 4, true);
    else if (!strcmp(state, "home-display"))
        render_launcher(1, true, 60, -1, false);
    else if (!strncmp(state, "welcome-", 8) && strlen(state) == 9 &&
             state[8] >= '1' && state[8] - '1' < WELCOME_PAGES)
        render_welcome((unsigned)(state[8] - '1'));
    else if (!strcmp(state, "setup-prepare"))
        render_setup(SETUP_PREPARE);
    else if (!strcmp(state, "setup-format"))
        render_setup(SETUP_FORMAT);
    else if (!strncmp(state, "theme-", 6) && theme_find(state + 6) >= 0)
        render_theme((unsigned)theme_find(state + 6), 0, false);
    else if (!strncmp(state, "home-", 5) && theme_find(state + 5) >= 0) {
        screen_set_theme((unsigned)theme_find(state + 5));
        render_launcher(0, false, 60, 4, false);
    }
    else if (!strcmp(state, "setup-before-restart"))
        render_setup(SETUP_FORMAT_BEFORE);
    else if (!strcmp(state, "setup-restart"))
        render_setup(SETUP_RESTART);
    else if (!strcmp(state, "confirm"))
        render_menu(3, true, true);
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
