#include "screen.h"
#include "apps.h"
#include "explorer.h"
#include "file-font.h"
#include "ui-font.h"
#include "sound.h"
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
// Keep button glyphs full size; the footer only spends 21 lines on controls.
enum { FOOTER_LINE = 219, FOOTER_PAD = 220, FOOTER_BUTTON = 222, FOOTER_TEXT = 226 };
// Keep one byte per pixel while composing. The only extra colors are the
// welcome illustration and two swatches per visible row in the theme picker.
enum { INK, MUTED, WHITE, CITRUS, EDGE, BEZEL, SWATCH, UI_BLACK = SWATCH + 2 * THEME_ROWS, UI_WHITE, UI_DARK, COLORS };
static uint8_t pixels[HEIGHT][WIDTH];
static uint32_t rgb[COLORS] = { [EDGE] = 0x9cad52, [BEZEL] = 0x2a382c, [UI_BLACK] = 0x000000, [UI_WHITE] = 0xf5f7f3, [UI_DARK] = 0x242824 };

static const struct flip_theme *theme = themes;

void screen_set_theme(unsigned index)
{
    theme = &themes[index < theme_count ? index : 0];
}

static void prepare_colors(void)
{
    rgb[INK] = theme->ink;
    rgb[MUTED] = theme->muted;
    rgb[WHITE] = theme->text;
    rgb[CITRUS] = theme->accent;
}

static int fd = -1;
static unsigned char *fb;
static struct fb_var_screeninfo var;
static struct fb_fix_screeninfo fix;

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

static void rect(unsigned x, unsigned y, unsigned w, unsigned h, uint8_t c)
{
    for (unsigned j = y; j < y + h && j < HEIGHT; ++j)
        if (x < WIDTH)
            memset(&pixels[j][x], c, w < WIDTH - x ? w : WIDTH - x);
}

static const unsigned char exclamation[7] = {4,4,4,4,4,0,4};
static const unsigned char question[7] = {14,17,1,2,4,0,4};
static const unsigned char period[7] = {0,0,0,0,0,0,4};
static const unsigned char slash[7] = {1,1,2,4,8,16,16};

static void text(unsigned x, unsigned y, const char *s, unsigned scale, uint8_t c)
{
    for (; *s; ++s, x += 6 * scale) {
        const unsigned char *glyph = *s >= 'A' && *s <= 'Z' ? font[*s - 'A']
                                   : *s >= '0' && *s <= '9' ? digits[*s - '0']
                                   : *s == '!' ? exclamation : *s == '?' ? question
                                   : *s == '.' ? period : *s == '/' ? slash : NULL;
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
    rect(0, 0, WIDTH, HEIGHT, INK);
    text(16, 15, section, 2, CITRUS);
    rect(12, 35, 296, 1, MUTED);
}

static void face_button(unsigned x, unsigned y, const char *label, uint8_t color);
static void music_pad(unsigned x, unsigned y, bool horizontal);

static void center_button(unsigned x, unsigned y)
{
    face_button(x, y, "", WHITE);
    rect(x + 6, y + 6, 3, 3, CITRUS);
}

static void hint(unsigned x, const char *label, bool right)
{
    if (!label)
        return;
    unsigned icon = 0, skip = 0;
    if (!strncmp(label, "START ", 6)) {
        icon = 39; skip = 6;
    } else if (!strncmp(label, "SELECT ", 7)) {
        icon = 45; skip = 7;
    } else if ((label[0] == 'A' || label[0] == 'B' || label[0] == 'X' || label[0] == 'Y') && label[1] == ' ') {
        icon = 20; skip = 2;
    } else if (!strncmp(label, "UP DOWN ", 8)) {
        icon = 24; skip = 8;
    } else if (!strncmp(label, "LEFT RIGHT ", 11)) {
        icon = 24; skip = 11;
    } else if (!strncmp(label, "CENTER ", 7)) {
        icon = 20; skip = 7;
    }
    if (right)
        x -= icon + strlen(label + skip) * 6;
    if (skip == 2) {
        char button[] = {label[0], 0};
        face_button(x, FOOTER_BUTTON, button, label[0] == 'A' ? CITRUS : WHITE);
    } else if (skip == 6) {
        rect(x, FOOTER_BUTTON + 2, 34, 11, MUTED);
        text(x + 2, FOOTER_TEXT, "START", 1, WHITE);
    } else if (icon == 45) {
        rect(x, FOOTER_BUTTON + 2, 40, 11, MUTED);
        text(x + 2, FOOTER_TEXT, "SELECT", 1, WHITE);
    } else if (skip == 7) {
        center_button(x, FOOTER_BUTTON);
    } else if (skip) {
        music_pad(x, FOOTER_PAD, skip == 11);
    }
    text(x + icon, FOOTER_TEXT, label + skip, 1, WHITE);
}

static void footer(const char *left, const char *middle, const char *right)
{
    rect(12, FOOTER_LINE, 296, 1, MUTED);
    hint(14, left, false);
    hint(112, middle, false);
    hint(306, right, true);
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
    frame(confirming ? (selected == SETTING_SHUTDOWN ? "SHUT DOWN" : "RESTART") : "SETTINGS");
    if (confirming) {
        row(99, 41, "CANCEL", !proceed);
        row(149, 41, "CONFIRM", proceed);
    } else {
        static const char *const labels[] = {"THEME", "BRIGHTNESS", "SOUND", "USB TOOLS",
                                             "HELP", "RESTART", "SHUT DOWN"};
        for (unsigned i = 0; i < SETTING_COUNT; ++i)
            row(43 + i * 24, 21, labels[i], selected == i);
    }
    footer("A SELECT", "B BACK", "UP DOWN MOVE");
}

static void render_usb(unsigned selected, const char *status)
{
    frame("USB TOOLS");
    row(62, 32, "SERIAL CONSOLE", selected == 0);
    row(102, 32, "FILE TRANSFER", selected == 1);
    row(142, 32, "USB OFF", selected == 2);
    row(182, 32, "SAVE USB LOG", selected == 3);
    text(18, 44, status, 1, WHITE);
    footer("A SELECT", "B BACK", "UP DOWN MOVE");
}

static void render_theme(unsigned selected, unsigned saved, bool save_failed)
{
    screen_set_theme(selected);
    frame("THEME");
    char position[20];
    snprintf(position, sizeof(position), "%u OF %u", selected + 1, theme_count);
    text(306 - strlen(position) * 6, 19, position, 1, WHITE);
    if (save_failed)
        text(18, 44, "NOT SAVED  CHECK DATA", 1, WHITE);
    const unsigned start = selected - selected % THEME_ROWS;
    for (unsigned i = start; i < start + THEME_ROWS && i < theme_count; ++i) {
        const unsigned y = 59 + (i - start) * 30;
        row(y, 26, themes[i].label, i == selected);
        unsigned swatch = SWATCH + 2 * (i - start);
        rgb[swatch] = themes[i].ink;
        rgb[swatch + 1] = themes[i].accent;
        rect(274, y + 6, 18, 14, swatch);
        rect(277, y + 9, 12, 8, swatch + 1);
        if (i == saved) {
            uint8_t color = i == selected ? INK : WHITE;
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
    prepare_colors();
    uint32_t native[COLORS];
    for (unsigned i = 0; i < COLORS; ++i) {
        uint32_t c = rgb[i];
        native[i] = pack(c >> 16, &var.red) | pack((c >> 8) & 255, &var.green)
                  | pack(c & 255, &var.blue);
    }
    const unsigned bytes = var.bits_per_pixel / 8;
    for (unsigned y = 0; y < HEIGHT; ++y) {
        unsigned char *dst = fb + (y + var.yoffset) * fix.line_length
                                + var.xoffset * bytes;
        for (unsigned x = 0; x < WIDTH; ++x) {
            uint32_t color = native[pixels[y][x]];
            for (unsigned b = 0; b < bytes; ++b)
                *dst++ = (unsigned char)(color >> (8 * b));
        }
    }
    return true;
}

bool screen_console(bool graphics)
{
    return ioctl(STDIN_FILENO, KDSETMODE, graphics ? KD_GRAPHICS : KD_TEXT) == 0;
}

void screen_close(void)
{
    // Releasing the mapping must not show fbcon between Flip screens.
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
    if (!screen_console(true))
        goto fail;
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

static void render_games(const struct file_view *v);

static void render_launcher(unsigned selected, bool opened, int charge, bool charging, bool data_refused)
{
    (void)opened;
    struct file_view v = {.games = true, .home = true, .systems = true,
        .count = 6, .selected = selected, .charge = charge, .charging = charging,
        .notice = data_refused ? "DATA unavailable" : NULL};
    const char *names[] = {"Recently Played", "Game Boy", "Game Boy Advance", "Game Boy Color", "Apps", "Settings"};
    for (unsigned i = 0; i < v.count; ++i) strcpy(v.rows[i].name, names[i]);
    render_games(&v);
}

bool screen_launcher(unsigned selected, bool opened, int charge, bool charging, bool data_refused)
{
    if (!fb)
        return false;
    render_launcher(selected, opened, charge, charging, data_refused);
    return present();
}

// Keep brightness and volume in the same layout. Brightness can fill half a bar.
static void render_adjustment(const char *title, const char *label, int level,
                              int maximum, const char *value, const char *status)
{
    frame(title);
    text(18, 84, label, 2, WHITE);
    if (level >= 0) {
        for (int i = 0; i < 10; ++i) {
            int amount = level * 10 - i * maximum;
            unsigned x = 18 + i * 29;
            rect(x, 117, 23, 16, amount >= maximum ? CITRUS : MUTED);
            if (amount > 0 && amount < maximum)
                rect(x, 117, (23 * amount + maximum / 2) / maximum, 16, CITRUS);
        }
        text(18, 146, value, 2, CITRUS);
    }
    text(18, 180, status, 1, WHITE);
    footer("B BACK", NULL, level >= 0 ? "LEFT RIGHT ADJUST" : NULL);
}

static void render_display(int percent)
{
    char value[20];
    snprintf(value, sizeof(value), "%d OF 100", percent);
    render_adjustment("BRIGHTNESS", "SCREEN BRIGHTNESS", percent, 100, value,
                      percent < 0 ? "BACKLIGHT UNAVAILABLE" : "HOLD LEFT OR RIGHT TO ADJUST");
}

bool screen_display(int percent)
{
    if (!fb)
        return false;
    render_display(percent);
    return present();
}

static void render_sound(int level, const char *status)
{
    char value[20];
    snprintf(value, sizeof(value), "%d OF %d", level, SOUND_MAX);
    render_adjustment("SOUND", "SOFTWARE VOLUME", level, SOUND_MAX, value, status);
}

bool screen_sound(int level, const char *status)
{
    if (!fb)
        return false;
    render_sound(level, status);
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

static void app_label(unsigned x, unsigned y, const char *name, unsigned scale, uint8_t color)
{
    char label[APP_DESCRIPTION];
    size_t i = 0;
    for (; name[i] && i + 1 < sizeof label; ++i) {
        char c = name[i];
        label[i] = c >= 'a' && c <= 'z' ? c - 'a' + 'A' :
                   c == '-' || c == '_' ? ' ' : c;
    }
    label[i] = 0;
    text(x, y, label, scale, color);
}

static void app_icon(unsigned x, unsigned y, enum app_icon icon, uint8_t c)
{
    if (icon == APP_MUSIC) {
        rect(x + 7, y, 2, 11, c);
        rect(x + 7, y, 6, 2, c);
        rect(x + 2, y + 8, 7, 5, c);
    } else if (icon == APP_TOOL) {
        rect(x + 5, y, 4, 13, c);
        rect(x, y + 4, 14, 5, c);
        rect(x + 3, y + 2, 8, 9, c);
    } else {
        rect(x, y + 1, 14, 1, c);
        rect(x, y + 11, 14, 1, c);
        rect(x, y + 2, 1, 9, c);
        rect(x + 13, y + 2, 1, 9, c);
        rect(x + 3, y + 4, 1, 3, c);
        rect(x + 4, y + 5, 2, 1, c);
        rect(x + 7, y + 8, 4, 1, c);
    }
}

// Use identical word wrapping for scrolling and rendering, including blank log lines.
static const char *detail_line(const char *value, char *line)
{
    while (*value == ' ')
        ++value;
    size_t n = strcspn(value, "\n");
    if (n >= APP_DESCRIPTION) {
        n = APP_DESCRIPTION - 1;
        for (size_t split = n; split > 0; --split)
            if (value[split] == ' ') {
                n = split;
                break;
            }
    }
    if (line) {
        memcpy(line, value, n);
        line[n] = 0;
    }
    value += n;
    return *value == '\n' ? value + 1 : value;
}

static unsigned detail_y(enum apps_view view)
{
    return view == APPS_MANUAL ? 82 : 94;
}

unsigned screen_app_scroll_max(enum apps_view view, const char *detail)
{
    unsigned rows = 1 + (202 - detail_y(view)) / 14;
    unsigned lines = 0;
    for (; *detail; detail = detail_line(detail, NULL))
        ++lines;
    return lines > rows ? lines - rows : 0;
}

static void render_apps(const struct app_entry *apps, size_t count, size_t selected,
                        enum apps_view view, unsigned action, unsigned scroll, int charge, bool charging,
                        const char *status, const char *detail)
{
    frame(view == APPS_ADD ? "ADD APPS" : view == APPS_ACTIONS ? "APP OPTIONS" :
          view == APPS_MANUAL ? "APP HELP" : view == APPS_RESULT ? "APP OUTPUT" : "APPS");
    battery_icon(charge, charging);
    if (view == APPS_ACTIONS || view == APPS_MANUAL || view == APPS_RESULT) {
        const struct app_entry *app = &apps[selected];
        app_label(16, 51, app->title, strlen(app->title) > 23 ? 1 : 2, CITRUS);
        if (view == APPS_ACTIONS) {
            row(84, 30, app->favorite ? "REMOVE FAVORITE" : "ADD FAVORITE", action == 0);
            row(122, 30, "HELP", action == 1);
            if (detail)
                row(160, 30, "LAST OUTPUT", action == 2);
            footer("A SELECT", "B BACK", "UP DOWN MOVE");
        } else {
            if (view == APPS_RESULT)
                app_label(16, 77, status, 1, CITRUS);
            for (unsigned i = 0; i < scroll && *detail; ++i)
                detail = detail_line(detail, NULL);
            for (unsigned y = detail_y(view); *detail && y <= 202; y += 14) {
                char line[APP_DESCRIPTION];
                detail = detail_line(detail, line);
                app_label(16, y, line, 1, WHITE);
            }
            footer("B BACK", NULL, scroll || *detail ? "UP DOWN SCROLL" : NULL);
        }
        return;
    }
    if (view == APPS_ADD) {
        text(16, 52, "1  USE USB FILE TRANSFER OR A CARD READER", 1, WHITE);
        text(16, 77, "2  OPEN DATA/APPS. COPY EITHER:", 1, WHITE);
        text(28, 97, "A MIYOOCFW MUSL .IPK OR .SH SCRIPT", 1, CITRUS);
        text(28, 113, "OR A FOLDER WITH LAUNCH.SH INSIDE", 1, CITRUS);
        text(16, 140, "3  FINISH TRANSFER AND GO TO APPS", 1, WHITE);
        text(16, 165, "4  APPS   A TO RUN", 1, WHITE);
        text(16, 194, "ONLY RUN APPS YOU TRUST", 1, CITRUS);
        footer("B BACK", NULL, NULL);
        return;
    }
    if (!count) {
        text(16, 87, "NO APPS YET", 2, WHITE);
        text(16, 117, "COPY AN APP TO DATA/APPS", 1, CITRUS);
        if (status)
            text(16, 193, status, 1, WHITE);
        footer("A ADD APPS", "B BACK", "Y REFRESH");
        return;
    }
    const size_t rows = APP_ROWS, first = selected - selected % rows;
    for (size_t i = first; i < first + rows && i < count; ++i) {
        const unsigned y = 44 + (i - first) * 28;
        const bool active = i == selected;
        const uint8_t color = active ? INK : WHITE;
        const unsigned scale = strlen(apps[i].title) > 19 ? 1 : 2;
        rect(16, y, 288, 24, active ? CITRUS : MUTED);
        app_icon(25, y + 5, apps[i].icon, color);
        app_label(50, y + (24 - 7 * scale) / 2, apps[i].title, scale, color);
        if (apps[i].favorite) {
            rect(286, y + 9, 9, 3, color);
            rect(289, y + 6, 3, 9, color);
        }
    }
    app_label(16, 193, status ? status : apps[selected].description, 1, WHITE);
    char position[24];
    snprintf(position, sizeof position, "%u OF %u", (unsigned)selected + 1, (unsigned)count);
    text(304 - strlen(position) * 6, 207, position, 1, CITRUS);
    if (count > APP_ROWS)
        text(16, 207, "LEFT/RIGHT PAGE   L1/R1 INITIAL", 1, CITRUS);
    rect(12, FOOTER_LINE, 296, 1, MUTED);
    hint(14, "A RUN", false);
    hint(58, "B BACK", false);
    hint(108, "X ADD", false);
    hint(152, "Y RESCAN", false);
    hint(306, "SELECT OPTIONS", true);
}

void screen_apps(const struct app_entry *apps, size_t count, size_t selected, enum apps_view view,
                 unsigned action, unsigned scroll, int charge, bool charging, const char *status, const char *detail)
{
    if (!fb)
        return;
    render_apps(apps, count, selected, view, action, scroll, charge, charging, status, detail);
    present();
}

// Names and edited text need case and punctuation that the menu font folds.
static void file_text(unsigned x, unsigned y, const char *s, unsigned limit, unsigned color)
{
    for (; limit && *s; ++s, x += 6, --limit) {
        unsigned c = (unsigned char)*s;
        if (c < 32 || c > 126) c = '?';
        for (unsigned r = 0; r < 6; ++r)
            for (unsigned i = 0; i < 6; ++i)
                if (file_font[c - 32][r] & (128 >> i)) rect(x+i, y+r, 1, 1, color);
    }
}

static void document_text(const struct file_view *v)
{
    file_text(16, 41, v->document, 41, WHITE);
    if (v->dirty) text(271, 41, "EDITED", 1, CITRUS);
    // Retain four rows before the cursor without a large line index.
    size_t lines[5] = {0}, line = 0, pos = 0;
    while ((pos = text_next_line(v->input, pos)) <= v->cursor)
        lines[++line % 5] = pos;
    pos = lines[line > 4 ? (line - 4) % 5 : 0];
    for (unsigned y = 53; y < 103; y += 10) {
        size_t next = text_next_line(v->input, pos);
        size_t n = next == SIZE_MAX ? v->length - pos : next - pos;
        if (n && v->input[pos+n-1] == '\n') --n;
        file_text(16, y, v->input + pos, n, WHITE);
        if (v->cursor >= pos && v->cursor < next)
            rect(16 + 6*(v->cursor - pos), y+7, 6, 2, CITRUS);
        if (next == SIZE_MAX) break;
        pos = next;
    }
}

// Native 320x240 layout. Fixed bitmap glyphs; no font engine or idle animation.
static unsigned ui_code(const char **s)
{
    unsigned c = (unsigned char)*(*s)++;
    if (c >= 0xc2 && c <= 0xc3 && ((unsigned char)**s & 0xc0) == 0x80)
        c = ((c & 31) << 6) | ((unsigned char)*(*s)++ & 63);
    return c;
}

static const struct ui_glyph *ui_glyph(unsigned code, bool small)
{
    const struct ui_glyph *font = small ? ui_small : ui_large;
    if (code >= 32 && code <= 126) return &font[code - 32];
    for (unsigned i = 95; i < sizeof ui_large / sizeof *ui_large; ++i)
        if (font[i].code == code) return &font[i];
    return &font['?' - 32];
}

static unsigned ui_width(const char *s, bool small)
{
    unsigned width = 0;
    while (*s) width += ui_glyph(ui_code(&s), small)->width;
    return width;
}

static void ui_text(unsigned x, unsigned y, const char *s, unsigned limit, bool small, unsigned color)
{
    bool clipped = ui_width(s, small) > limit;
    unsigned dots = clipped ? ui_width("...", small) : 0;
    if (dots > limit) return;
    unsigned end = x + limit - dots;
    while (*s) {
        const struct ui_glyph *g = ui_glyph(ui_code(&s), small);
        if (x + g->width > end) break;
        const unsigned char *bits = ui_bits + g->offset;
        unsigned stride = (g->width + 7) / 8;
        for (unsigned r = 0; r < g->height; ++r, bits += stride) {
            unsigned row = bits[0];
            if (stride > 1) row |= (unsigned)bits[1] << 8;
            if (stride > 2) row |= (unsigned)bits[2] << 16;
            for (unsigned col = 0; col < g->width; ++col)
                if (row & (1u << col)) rect(x + col, y + r, 1, 1, color);
        }
        x += g->width;
    }
    if (clipped) ui_text(x, y, "...", dots, small, color);
}

static void ui_circle(int cx, int cy, int r, unsigned color)
{
    for (int y = -r; y <= r; ++y)
        for (int x = -r; x <= r; ++x)
            if (x*x + y*y <= r*r) rect(cx+x, cy+y, 1, 1, color);
}

static void ui_pill(unsigned x, unsigned y, unsigned width, unsigned height)
{
    unsigned r = height / 2;
    rect(x+r, y, width-2*r, height, UI_WHITE);
    ui_circle(x+r, y+r, r, UI_WHITE);
    ui_circle(x+width-r-1, y+r, r, UI_WHITE);
}

static unsigned ui_hint(unsigned x, const char *button, const char *action)
{
    ui_circle(x+9, 225, 9, UI_WHITE);
    ui_text(x+9-ui_width(button, true)/2, 216, button, 16, true, UI_BLACK);
    ui_text(x+23, 216, action, 100, true, UI_WHITE);
    return x + 23 + ui_width(action, true) + 13;
}

static void render_games(const struct file_view *v)
{
    rect(0, 0, WIDTH, HEIGHT, UI_BLACK);
    // Quiet battery, never a power/suspend instruction.
    rect(289, 8, 21, 10, UI_WHITE);
    rect(291, 10, 17, 6, UI_BLACK);
    rect(310, 11, 2, 4, UI_WHITE);
    if (v->charge >= 0) rect(292, 11, v->charge * 3, 4, UI_WHITE);
    else ui_text(296, 4, "?", 12, true, UI_WHITE);
    if (v->charging) ui_text(278, 4, "+", 10, true, UI_WHITE);
    unsigned top = 28, height = 28;
    if (!v->home && v->folder) {
        if (v->options) {
            // Two static lines retain context for long ROM names.
            const char *s = v->folder, *end = s;
            unsigned width = 0;
            while (*end) {
                const char *next = end;
                unsigned w = ui_glyph(ui_code(&next), true)->width;
                if (width + w > 264) break;
                width += w; end = next;
            }
            char title[NAME_SIZE];
            snprintf(title, sizeof title, "%.*s", (int)(end-s), s);
            ui_text(12, 1, title, 264, true, UI_WHITE);
            if (*end) ui_text(12, 16, end, 296, true, UI_WHITE);
            top = 48; height = 24;
        } else ui_text(12, 2, v->folder, 260, true, UI_WHITE);
    }
    for (unsigned i = 0; i < v->count; ++i) {
        const char *label = v->rows[i].name;
        unsigned y = top + height*i;
        bool selected = i == v->selected;
        if (selected) {
            unsigned w = ui_width(label, false) + 24;
            if (w > 300) w = 300;
            if (w < height) w = height;
            ui_pill(10, y, w, height-2);
        }
        ui_text(22, y, label, 276, false, selected ? UI_BLACK : UI_WHITE);
    }
    if (!v->count) ui_text(22, 70, "No games", 276, false, UI_WHITE);
    if (v->notice) ui_text(12, 195, v->notice, 296, true, UI_WHITE);
    else if (v->options && v->count && ui_width(v->rows[v->selected].name, false) > 276)
        ui_text(12, 195, v->rows[v->selected].name, 296, true, UI_WHITE);
    unsigned x = 12;
    if (!v->home) x = ui_hint(x, "B", "Back");
    if (v->count) x = ui_hint(x, "A", v->options ? "Okay" : "Open");
    if (!v->home && !v->options && v->count) ui_hint(x, "X", "Options");
}

void screen_files(const struct file_view *v)
{
    if (v->games) {
        render_games(v);
        present();
        return;
    }
    static const char *const titles[] = {"EXPLORER", "NEW FILE", "NEW FOLDER", "RENAME", "EDITOR"};
    frame(v->games ? "GAMES" : titles[v->mode]);
    if (v->mode == BROWSE) {
        file_text(16, 43, v->folder, 38, WHITE);
        if (v->previous) text(254, 43, "PREV", 1, CITRUS);
        if (v->more) text(282, 43, "NEXT", 1, CITRUS);
        for (unsigned i = 0; i < v->count; ++i) {
            unsigned y = 56 + 22*i, color = i == v->selected ? INK : WHITE;
            rect(16, y, 288, 19, i == v->selected ? CITRUS : MUTED);
            const struct file_row *item = &v->rows[i];
            file_text(22, y+6, item->name, 34, color);
            if (v->systems) continue;
            char size[24] = "DIR";
            if (!item->folder) snprintf(size, sizeof size, "%llu B", (unsigned long long)item->size);
            file_text(298 - 6*strlen(size), y+6, size, 12, color);
        }
        if (!v->count) text(16, 97, v->more ? "RIGHT FOR MORE" :
                            v->games ? "COPY MATCHING FILES TO DATA/ROMS" : "NO VISIBLE FILES", 1, WHITE);
        text(16, 191, v->notice ? v->notice :
             v->help ? v->help : "X NEW FILE    Y NEW FOLDER    SELECT RENAME", 1, CITRUS);
        if (v->count) file_text(16, 205, v->rows[v->selected].name, 48, WHITE);
        footer("A OPEN", "B BACK", "LEFT RIGHT PAGE");
    } else {
        const char *help = "L1 SHIFT   R1 ERASE   Y SPACE   L2 R2 MOVE";
        if (v->mode == EDIT) {
            document_text(v);
            if (v->discard) {
                text(16, 134, "DISCARD CHANGES?", 2, WHITE);
                footer("A DISCARD", "B KEEP EDITING", NULL);
                present();
                return;
            }
            help = v->moving ? "D PAD MOVES CURSOR    SELECT KEYBOARD" :
                               "L1 SHIFT  R1 ERASE  X NEW LINE  SELECT MOVE";
        } else {
            unsigned first = v->cursor > 45 ? v->cursor - 45 : 0;
            file_text(16, 65, v->input + first, 48, WHITE);
            rect(16 + 6*(v->cursor - first), 73, 6, 2, CITRUS);
        }
        text(16, 108, v->notice ? v->notice : help, 1, CITRUS);
        for (unsigned y = 0; y < KEY_ROWS; ++y)
            for (unsigned x = 0; x < KEY_COLS; ++x) {
                bool on = v->x == x && v->y == y;
                rect(16 + x*24, 123 + y*23, 22, 21, on ? CITRUS : MUTED);
                char ch = v->keys[y][x];
                if (ch == ' ') rect(22 + x*24, 137 + y*23, 10, 1, on ? INK : WHITE);
                else file_text(24 + x*24, 130 + y*23, &ch, 1, on ? INK : WHITE);
            }
        footer("A TYPE", "B CANCEL", v->mode == EDIT ? "START SAVE" : "START OK");
    }
    present();
}

static void render_guide(unsigned page)
{
    frame("QUICK GUIDE");
    text(16, 49, page ? "YOUR FILES" : "CONTROLS", 2, CITRUS);
    text(277, 51, page ? "2/2" : "1/2", 1, WHITE);
    static const char *const tips[][5] = {
        {"D-PAD   MOVE IN MENUS", "A   OPEN    B   GO BACK",
         "SELECT   APP OPTIONS    X   ADD APPS", "START   POWER MENU ON HOME",
         "CENTER   SCREEN ON/OFF"},
        {"MP3 FILES GO IN DATA/MUSIC", "COPY .IPK .SH OR FOLDERS TO DATA/APPS",
         "USE USB MTP OR A CARD READER", "SHUT DOWN BEFORE REMOVING THE SD CARD",
         "USB FILE TRANSFER USES MTP"},
    };
    for (unsigned i = 0; i < 5; ++i)
        text(16, 81 + i * 23, tips[page != 0][i], 1, WHITE);
    footer("B BACK", NULL, "LEFT RIGHT PAGE");
}

bool screen_guide(unsigned page)
{
    render_guide(page);
    return present();
}

static void welcome_handheld(void)
{
    // Match the near-vertical front silhouette of the open V90 (66 × 120).
    rect(223, 65, 58, 53, CITRUS);
    rect(219, 69, 66, 45, CITRUS);
    rect(224, 114, 56, 4, EDGE);
    rect(225, 72, 54, 39, INK);
    rect(228, 75, 48, 33, MUTED);
    text(240, 88, "FLIP", 1, WHITE);
    rect(240, 99, 23, 1, CITRUS);

    // Recessed hinge, equally tall lower shell, and real V90 control positions.
    rect(223, 118, 58, 8, EDGE);
    rect(235, 119, 34, 5, CITRUS);
    rect(219, 126, 66, 55, CITRUS);
    rect(223, 181, 58, 4, CITRUS);
    rect(223, 128, 58, 36, EDGE);
    rect(224, 129, 56, 34, CITRUS);
    rect(230, 134, 6, 18, INK);
    rect(224, 140, 18, 6, INK);
    rect(232, 141, 2, 4, MUTED);
    rect(249, 133, 4, 4, BEZEL);
    static const unsigned buttons[][2] = {{267,134},{261,140},{273,140},{267,146}};
    for (unsigned i = 0; i < sizeof(buttons) / sizeof(*buttons); ++i) {
        unsigned x = buttons[i][0], y = buttons[i][1];
        rect(x, y + 1, 5, 3, BEZEL);
        rect(x + 1, y, 3, 5, BEZEL);
    }
    rect(244, 154, 5, 2, BEZEL);
    rect(254, 154, 5, 2, BEZEL);
    rect(246, 152, 4, 2, BEZEL);
    rect(256, 152, 4, 2, BEZEL);

    for (unsigned y = 169; y < 179; y += 3)
        for (unsigned x = 225; x < 280; x += 3)
            rect(x, y, 1, 1, (x < 239 || x > 265) ? BEZEL : EDGE);
    rect(251, 174, 2, 2, WHITE);
}

static void render_welcome(unsigned page, bool clean_install)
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
        music_pad(18, 90, true);
        text(46, 94, "CHOOSE A TILE", 2, WHITE);
        face_button(20, 121, "A", CITRUS);
        text(46, 122, "OPEN", 2, WHITE);
        face_button(138, 121, "B", WHITE);
        text(163, 122, "GO BACK", 2, WHITE);
        center_button(20, 149);
        text(46, 150, "SCREEN ON OFF", 2, WHITE);
        text(18, 178, "THE V90 STAYS ON WHEN THE SCREEN IS OFF", 1, CITRUS);
        break;
    case 2:
        text(18, 94, "SETTINGS", 2, CITRUS);
        text(139, 98, "DISPLAY, USB AND POWER", 1, WHITE);
        text(18, 126, "APPS", 2, CITRUS);
        text(139, 130, "MUSIC AND SHORTCUTS", 1, WHITE);
        text(18, 158, "GAMES", 2, CITRUS);
        text(139, 162, "GB AND GBC IN DATA/ROMS", 1, WHITE);
        break;
    case 3:
        if (clean_install) {
            text(18, 91, "CLEAN INSTALL", 2, WHITE);
            text(18, 119, "THIS ERASES OLD DATA ON THE SD CARD.", 1, CITRUS);
            text(18, 143, "CONTINUE ONLY IF YOUR FILES ARE BACKED UP.", 1, WHITE);
            text(18, 173, "FLIP WILL SET UP SWAP AND DATA.", 1, WHITE);
            footer("A ERASE AND SET UP", NULL, "B BACK");
            return;
        }
        text(18, 91, "MAKE ROOM FOR FILES", 2, WHITE);
        text(18, 118, "FLIP USES THE FREE SPACE ON YOUR SD CARD", 1, WHITE);
        text(18, 143, "SWITCH OFF, THEN ON", 2, CITRUS);
        text(18, 173, "WAIT UNTIL FLIP SAYS IT IS SAFE", 1, WHITE);
        break;
    }
    footer(page == WELCOME_PAGES - 1 ? "A SET UP SD CARD" : "A CONTINUE",
           NULL, page ? "B BACK" : NULL);
}

bool screen_welcome(unsigned page, bool clean_install)
{
    if (!fb || page >= WELCOME_PAGES)
        return false;
    render_welcome(page, clean_install);
    return present();
}

static void render_setup(enum setup_stage stage)
{
    static const char *const headline[] = {
        "ADDING SPACE FOR FILES", "FORMATTING DATA",
        "FORMATTING DATA", "SD CARD READY",
        "ONE STEP LEFT", "SETUP DID NOT FINISH", "SD CARD STILL BUSY",
    };
    static const char *const detail[] = {
        "CHECKING THE SD CARD", "THEN HOME WILL OPEN",
        "SAVING YOUR SETUP", "SWITCH OFF, THEN ON",
        "SWITCH OFF, THEN ON", "SWITCH OFF, THEN ON", "TRYING TO SAVE AGAIN",
    };
    const bool safe = stage == SETUP_READY || stage == SETUP_CONTINUE || stage == SETUP_RETRY;
    frame("SD CARD SETUP");
    text(20, 91, headline[stage], 2, WHITE);
    text(20, 129, detail[stage], 2, CITRUS);
    if (safe)
        text(20, 161, stage == SETUP_READY ? "FLIP WILL OPEN HOME ON NEXT BOOT" :
             "FLIP WILL RETRY SETUP ON NEXT BOOT", 1, WHITE);
    footer(safe ? "SAFE TO SWITCH OFF NOW" : "KEEP THE V90 SWITCHED ON", NULL, NULL);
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

/* Single-pixel 15×15 circle used for the V90 face-button glyphs. */
static void face_button(unsigned x, unsigned y, const char *label, uint8_t color)
{
    static const uint16_t outline[15] = {
        0x03e0, 0x0c18, 0x1004, 0x2002, 0x2002,
        0x4001, 0x4001, 0x4001, 0x4001, 0x4001,
        0x2002, 0x2002, 0x1004, 0x0c18, 0x03e0
    };
    for (unsigned dy = 0; dy < 15; ++dy)
        for (unsigned dx = 0; dx < 15; ++dx)
            if (outline[dy] & (1u << dx))
                pixels[y + dy][x + dx] = color;
    text(x + 5, y + 4, label, 1, color);
}

static void music_pad(unsigned x, unsigned y, bool horizontal)
{
    rect(x + 5, y, 9, 19, WHITE);
    rect(x, y + 5, 19, 9, WHITE);
    rect(x + 6, y + 1, 7, 17, INK);
    rect(x + 1, y + 6, 17, 7, INK);
    if (horizontal) {
        rect(x + 1, y + 6, 5, 7, CITRUS);
        rect(x + 13, y + 6, 5, 7, CITRUS);
    } else {
        rect(x + 6, y + 1, 7, 5, CITRUS);
        rect(x + 6, y + 13, 7, 5, CITRUS);
    }
    for (unsigned i = 0; i < 3; ++i) {
        if (horizontal) {
            rect(x + 2 + i, y + 9 - i, 1, 1 + 2 * i, INK);
            rect(x + 16 - i, y + 9 - i, 1, 1 + 2 * i, INK);
        } else {
            rect(x + 9 - i, y + 2 + i, 1 + 2 * i, 1, INK);
            rect(x + 9 - i, y + 16 - i, 1 + 2 * i, 1, INK);
        }
    }
}

static void play_controls(const char *a, const char *b, bool track)
{
    rect(12, FOOTER_LINE, 296, 1, MUTED);
    if (a) {
        face_button(15, FOOTER_BUTTON, "A", CITRUS);
        text(37, FOOTER_TEXT, a, 1, WHITE);
    }
    face_button(112, FOOTER_BUTTON, "B", WHITE);
    text(134, FOOTER_TEXT, b, 1, WHITE);
    music_pad(233, FOOTER_PAD, track);
    text(259, FOOTER_TEXT, track ? "TRACK" : "BROWSE", 1, WHITE);
}

static const unsigned char colon[7] = {0,4,4,0,4,4,0};
static void clock_text(unsigned x, unsigned y, unsigned seconds)
{
    char label[8];
    if (seconds > 5999) seconds = 5999;
    snprintf(label, sizeof label, "%02u:%02u", seconds / 60, seconds % 60);
    text(x, y, label, 1, WHITE);
    for (unsigned i = 0; i < sizeof colon; ++i)
        if (colon[i]) rect(x + 14, y + i, 1, 1, WHITE);
}

bool screen_music_library(const char *const titles[MUSIC_LIBRARY_ROWS], unsigned first, unsigned selected,
                          unsigned total, const char *album, const char *notice)
{
    frame("LIBRARY");
    char count[16];
    snprintf(count, sizeof count, "%u MP3", total);
    text(306 - strlen(count) * 6, 19, count, 1, CITRUS);
    for (unsigned i = 0; i < MUSIC_LIBRARY_ROWS && titles[i]; ++i) {
        unsigned y = 43 + i * 32;
        bool active = first + i == selected;
        rect(16, y, 288, 28, active ? CITRUS : MUTED);
        char number[16];
        snprintf(number, sizeof number, "%02u", first + i + 1);
        text(24, y + 10, number, 1, active ? INK : WHITE);
        text(53, y + 7, titles[i], 2, active ? INK : WHITE);
    }
    if (!total)
        text(18, 106, "COPY MP3 TO MUSIC", 2, WHITE);
    if (notice)
        text(18, 207, notice, 1, CITRUS);
    else if (total) {
        text(18, 207, album, 1, WHITE);
        text(216, 207, "LEFT/RIGHT ALBUM", 1, CITRUS);
    }
    // Keep Options in the control strip rather than spending a row on the hint.
    if (total) {
        rect(12, FOOTER_LINE, 296, 1, MUTED);
        hint(14, "A PLAY", false);
        hint(74, "B BACK", false);
        hint(140, "START OPTIONS", false);
        hint(306, "UP DOWN BROWSE", true);
    } else {
        footer("B BACK", NULL, NULL);
    }
    return present();
}

bool screen_music_now(const char *title, const char *artist, unsigned index,
                      unsigned total, unsigned elapsed, unsigned length, bool paused,
                      bool shuffle)
{
    frame("MUSIC");
    rect(17, 57, 64, 64, MUTED);
    rect(26, 70, 46, 34, CITRUS);
    rect(30, 75, 38, 17, INK);
    rect(34, 79, 8, 8, WHITE);
    rect(56, 79, 8, 8, WHITE);
    rect(44, 82, 10, 2, MUTED);
    rect(36, 98, 26, 4, INK);
    text(95, 60, paused ? "PAUSED" : "NOW PLAYING", 1, CITRUS);
    text(94, strlen(title) > 11 ? 80 : 76, title, strlen(title) > 11 ? 2 : 3, WHITE);
    text(95, 105, artist, 1, WHITE);
    rect(17, 154, 286, 6, MUTED);
    unsigned progress = length ? (unsigned)(283u * (uint64_t)(elapsed < length ? elapsed : length) / length) : 0;
    if (progress) {
        rect(17, 154, progress, 6, CITRUS);
        rect(17 + progress, 151, 3, 12, CITRUS);
    }
    clock_text(17, 170, elapsed);
    if (length)
        clock_text(272, 170, length);
    char position[28];
    snprintf(position, sizeof position, "%02u OF %02u", index + 1, total);
    text(160 - strlen(position) * 3, 169, position, 1, WHITE);
    if (shuffle)
        text(18, 195, "SHUFFLE ON", 1, CITRUS);
    play_controls(paused ? "RESUME" : "PAUSE", "LIBRARY", true);
    return present();
}

bool screen_music_options(unsigned selected, bool shuffle)
{
    frame("MUSIC OPTIONS");
    row(82, 39, shuffle ? "SHUFFLE ON" : "SHUFFLE OFF", selected == 0);
    row(129, 39, "BUTTON MAPPING", selected == 1);
    play_controls("SELECT", "BACK", false);
    return present();
}

static void render_music_mapping(const char *const labels[8], unsigned selected, bool save_failed)
{
    frame("BUTTON MAPPING");
    text(18, 48, "BUTTON", 1, WHITE);
    text(72, 48, "TAP", 1, WHITE);
    text(194, 48, "HOLD", 1, WHITE);
    static const char *const keys[] = {"L1", "R1", "L2", "R2"};
    for (unsigned k = 0; k < 4; ++k) {
        unsigned y = 66 + 34 * k;
        rect(17, y, 39, 28, MUTED);
        text(24, y + 10, keys[k], 1, WHITE);
        for (unsigned g = 0; g < 2; ++g) {
            unsigned column = 64 + g * 122;
            unsigned slot = 2 * k + g;
            bool focus = selected == slot;
            rect(column, y, 117, 28, focus ? CITRUS : MUTED);
            text(column + 8, y + 10, labels[slot], 1, focus ? INK : WHITE);
        }
    }
    if (save_failed)
        text(222, 195, "NOT SAVED", 1, CITRUS);
    rect(12, FOOTER_LINE, 296, 1, MUTED);
    face_button(15, FOOTER_BUTTON, "A", CITRUS);
    text(36, FOOTER_TEXT, "CHANGE", 1, WHITE);
    if (save_failed) {
        rect(110, FOOTER_BUTTON - 1, 42, 16, WHITE);
        rect(111, FOOTER_BUTTON, 40, 14, INK);
        text(116, FOOTER_TEXT, "START", 1, WHITE);
        text(159, FOOTER_TEXT, "DISCARD", 1, WHITE);
    } else {
        face_button(112, FOOTER_BUTTON, "X", WHITE);
        text(134, FOOTER_TEXT, "RESTORE DEFAULTS", 1, WHITE);
    }
    face_button(240, FOOTER_BUTTON, "B", WHITE);
    text(261, FOOTER_TEXT, save_failed ? "RETRY" : "BACK", 1, WHITE);
}

bool screen_music_mapping(const char *const labels[8], unsigned selected, bool save_failed)
{
    render_music_mapping(labels, selected, save_failed);
    return present();
}

int screen_preview(const char *state, const char *path)
{
    if (!strcmp(state, "settings"))
        render_menu(0, false, false);
    else if (!strcmp(state, "restart"))
        render_menu(SETTING_RESTART, false, false);
    else if (!strcmp(state, "shutdown"))
        render_menu(SETTING_SHUTDOWN, false, false);
    else if (!strcmp(state, "usb"))
        render_usb(0, "SERIAL TRUSTED HOST ONLY");
    else if (!strcmp(state, "home"))
        render_launcher(0, false, 4, false, false);
    else if (!strcmp(state, "home-data-refused"))
        render_launcher(0, false, 4, false, true);
    else if (!strcmp(state, "home-empty"))
        render_launcher(0, false, 0, false, false);
    else if (!strcmp(state, "home-unknown"))
        render_launcher(0, false, -1, false, false);
    else if (!strcmp(state, "home-charging"))
        render_launcher(0, false, 4, true, false);
    else if (!strcmp(state, "home-apps"))
        render_launcher(1, false, 4, false, false);
    else if (!strcmp(state, "home-games"))
        render_launcher(2, false, 4, false, false);
    else if (!strcmp(state, "sound"))
        render_sound(SOUND_DEFAULT, "USE WHEEL FOR EVERYDAY VOLUME");
    else if (!strcmp(state, "display"))
        render_display(60);
    else if (!strcmp(state, "guide-controls") || !strcmp(state, "guide-files"))
        render_guide(!strcmp(state, "guide-files"));
    else if (!strcmp(state, "apps-add"))
        render_apps(NULL, 0, 0, APPS_ADD, 0, 0, 4, false, NULL, NULL);
    else if (!strncmp(state, "apps-", 5)) {
        const struct app_entry entries[] = {
            {.title = "Hello Folder", .description = "Reads a file from its own folder",
             .icon = APP_TOOL, .favorite = true, .bundle = true},
            {.title = "Music", .description = "Local music player", .icon = APP_MUSIC},
        };
        enum apps_view view;
        if (!strcmp(state, "apps-list")) view = APPS_LIST;
        else if (!strcmp(state, "apps-options")) view = APPS_ACTIONS;
        else if (!strcmp(state, "apps-manual")) view = APPS_MANUAL;
        else if (!strcmp(state, "apps-result")) view = APPS_RESULT;
        else return 2;
        render_apps(entries, 2, 0, view, 0, 0, 4, false,
                    view == APPS_RESULT ? "APP FINISHED" : NULL,
                    view == APPS_MANUAL ? "This app reads message.txt from its own folder." :
                    "Hello from an app folder!");
    }
    else if (!strcmp(state, "games-list") || !strcmp(state, "games-options")) {
        bool options = !strcmp(state, "games-options");
        struct file_view v = {.games = true, .systems = true, .options = options,
            .folder = options ? "Dragon Warrior I & II - The Legendary Adventure.gb" : "Game Boy",
            .count = 6, .selected = options ? 4 : 1, .charge = 4};
        const char *titles[] = {"Alleyway", "Dragon Warrior I & II", "Kirby's Dream Land", "Super Mario Land", "Tetris", "The Legend of Zelda"};
        const char *rows[] = {"Core: * Gambatte", "BIOS: * DATA/BIOS", "Display: * Soft aspect", "CPU: System (core)", "Save options", "Reset to defaults"};
        for (unsigned i = 0; i < v.count; ++i) strcpy(v.rows[i].name, options ? rows[i] : titles[i]);
        render_games(&v);
    }
    else if (!strcmp(state, "games-empty"))
        render_launcher(HOME_GAMES, true, 4, false, false);
    else if (!strncmp(state, "welcome-", 8) && strlen(state) == 9 &&
             state[8] >= '1' && state[8] - '1' < WELCOME_PAGES)
        render_welcome((unsigned)(state[8] - '1'), false);
    else if (!strcmp(state, "setup-prepare"))
        render_setup(SETUP_PREPARE);
    else if (!strcmp(state, "setup-format"))
        render_setup(SETUP_FORMAT);
    else if (!strncmp(state, "theme-", 6) && theme_find(state + 6) >= 0)
        render_theme((unsigned)theme_find(state + 6), 0, false);
    else if (!strncmp(state, "home-", 5) && theme_find(state + 5) >= 0) {
        screen_set_theme((unsigned)theme_find(state + 5));
        render_launcher(0, false, 4, false, false);
    }
    else if (!strcmp(state, "setup-finalize"))
        render_setup(SETUP_FORMAT_BEFORE);
    else if (!strcmp(state, "setup-ready"))
        render_setup(SETUP_READY);
    else if (!strcmp(state, "music-library")) {
        const char *const tracks[] = {"ALL STAR", "NIGHT DRIVE", "SUNDAY MORNING",
            "FLOWER IN A HURRICANE", "THE LAST TRACK"
        };
        screen_music_library(tracks, 0, 0, MUSIC_LIBRARY_ROWS, "MUSIC", NULL);
    }
    else if (!strcmp(state, "music-playing"))
        screen_music_now("ALL STAR", "SMASH MOUTH", 0, 3, 55, 200, false, false);
    else if (!strcmp(state, "music-options"))
        screen_music_options(1, false);
    else if (!strcmp(state, "music-mapping")) {
        const char *const defaults[] = {"PREV TRACK", "BACK 5 SEC",
            "NEXT TRACK", "FWD 5 SEC", "SHUFFLE", "PREV ALBUM",
            "PLAY PAUSE", "NONE"};
        render_music_mapping(defaults, 3, false);
    }
    else if (!strcmp(state, "confirm"))
        render_menu(SETTING_SHUTDOWN, true, true);
    else
        return 2;

    prepare_colors();
    FILE *f = fopen(path, "wb");
    if (!f)
        return 1;
    fprintf(f, "P6\n%d %d\n255\n", WIDTH, HEIGHT);
    for (unsigned y = 0; y < HEIGHT; ++y)
        for (unsigned x = 0; x < WIDTH; ++x) {
            uint32_t c = rgb[pixels[y][x]];
            unsigned char rgb[3] = {c >> 16, c >> 8, c};
            fwrite(rgb, 1, sizeof(rgb), f);
        }
    return fclose(f) != 0;
}
