#include "screen.h"
#include "apps.h"
#include "explorer.h"
#include "file-font.h"
#include "ui-font.h"
#include "sound.h"
#include "music/title.h"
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
// Keep one byte per pixel while composing. The only extra colors are the
// welcome illustration and two swatches per visible row in the theme picker.
enum { INK, MUTED, WHITE, CITRUS, EDGE, BEZEL, SWATCH, COLORS = SWATCH + 2 * THEME_ROWS };
static uint8_t pixels[HEIGHT][WIDTH];
static uint32_t rgb[COLORS] = { [EDGE] = 0xa2a2a2, [BEZEL] = 0x303030 };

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

static void rect(unsigned x, unsigned y, unsigned w, unsigned h, uint8_t c)
{
    for (unsigned j = y; j < y + h && j < HEIGHT; ++j)
        if (x < WIDTH)
            memset(&pixels[j][x], c, w < WIDTH - x ? w : WIDTH - x);
}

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

static unsigned glyph_row(const unsigned char *bits, unsigned stride)
{
    unsigned row = bits[0];
    if (stride > 1) row |= (unsigned)bits[1] << 8;
    if (stride > 2) row |= (unsigned)bits[2] << 16;
    return row;
}

// Match the visible glyphs, including the ellipsis when a label is shortened.
static unsigned centered_text_y(unsigned center, const char *s, unsigned limit,
                                bool small, unsigned dots)
{
    unsigned first = HEIGHT, last = 0;
    for (unsigned part = 0; part <= (dots != 0); ++part, s = "...", limit = dots) {
        while (*s) {
            const struct ui_glyph *g = ui_glyph(ui_code(&s), small);
            if (g->width > limit) break;
            limit -= g->width;
            if (!g->height) continue;
            if (g->top < first) first = g->top;
            if (g->height - 1u > last) last = g->height - 1u;
        }
    }
    unsigned middle = first <= last ? (first + last) / 2 : 0;
    return center >= middle ? center - middle : 0;
}

static void draw_ui_text(unsigned x, unsigned y, const char *s, unsigned limit,
                         bool small, unsigned color, bool centered)
{
    if (x >= WIDTH || y >= HEIGHT) return;
    if (limit > WIDTH - x) limit = WIDTH - x;
    bool clipped = ui_width(s, small) > limit;
    unsigned dots = clipped ? ui_width("...", small) : 0;
    if (dots > limit) return;
    if (centered) y = centered_text_y(y, s, limit - dots, small, dots);
    unsigned end = x + limit - dots;
    while (*s) {
        const struct ui_glyph *g = ui_glyph(ui_code(&s), small);
        if (x + g->width > end) break;
        const unsigned char *bits = ui_bits + g->offset;
        unsigned stride = (g->width + 7) / 8;
        // Clip once per glyph so lit pixels can go straight into the canvas.
        unsigned h = g->height < HEIGHT-y ? g->height : HEIGHT-y;
        for (unsigned r = 0; r < h; ++r, bits += stride) {
            unsigned row = glyph_row(bits, stride);
            for (unsigned col = 0; col < g->width; ++col)
                if (row & (1u << col)) pixels[y+r][x+col] = color;
        }
        x += g->width;
    }
    if (clipped) draw_ui_text(x, y, "...", dots, small, color, false);
}

static void ui_text(unsigned x, unsigned y, const char *s, unsigned limit, bool small, unsigned color)
{
    draw_ui_text(x, y, s, limit, small, color, false);
}

static void ui_circle(int cx, int cy, int r, unsigned color)
{
    int x = r;
    for (int y = 0; y <= r; ++y) {
        while (x*x + y*y > r*r) --x;
        rect(cx-x, cy+y, 2*x+1, 1, color);
        if (y) rect(cx-x, cy-y, 2*x+1, 1, color);
    }
}

static void ui_pill(unsigned x, unsigned y, unsigned width, unsigned height)
{
    unsigned r = height / 2;
    if (width < 2*r+1) width = 2*r+1;
    rect(x+r, y, width-2*r, 2*r+1, CITRUS);
    ui_circle(x+r, y+r, r, CITRUS);
    ui_circle(x+width-r-1, y+r, r, CITRUS);
}

static unsigned ui_badge(unsigned x, unsigned y, const char *button)
{
    unsigned w = ui_width(button, true);
    unsigned badge = w > 10 ? w + 10 : 19;
    if (badge == 19) ui_circle(x+9, y+9, 9, CITRUS);
    else ui_pill(x, y, badge, 18);
    ui_text(x+(badge-w)/2, y, button, w, true, INK);
    return badge;
}

static unsigned ui_hint_at(unsigned x, unsigned y, const char *button, const char *action)
{
    x += ui_badge(x, y, button) + 4;
    if (x < WIDTH-10) ui_text(x, y, action, WIDTH-10-x, true, WHITE);
    return x + ui_width(action, true) + 13;
}

static unsigned ui_hint(unsigned x, const char *button, const char *action)
{
    return ui_hint_at(x, 216, button, action);
}

static unsigned back_hint(void)
{
    return ui_hint(12, "B", "Back");
}

static void frame(const char *title)
{
    rect(0, 0, WIDTH, HEIGHT, INK);
    ui_text(12, 2, title, 260, true, WHITE);
}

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

static void note_at(unsigned y, const char *message)
{
    if (!message) return;
    // Keep diagnostics readable in full, including a trailing error code.
    if (ui_width(message, true) > 296 && strlen(message) <= 49)
        file_text(12, y+6, message, 49, WHITE);
    else ui_text(12, y, message, 296, true, WHITE);
}

static void note(const char *message)
{
    note_at(195, message);
}

static void row(unsigned y, unsigned height, const char *label, unsigned limit, bool active)
{
    if (active) {
        unsigned w = ui_width(label, false);
        if (w > limit) w = limit;
        ui_pill(10, y + 10 - (height - 2) / 2, w + 24, height - 2);
    }
    draw_ui_text(22, y + 10, label, limit, false, active ? INK : WHITE, true);
}

static void render_menu(unsigned selected, bool confirming, bool proceed, bool autostart)
{
    static const char *const labels[] = {"Theme", "Brightness", "Sound", "USB Tools",
                                         "Help", "Auto-start", "Restart", "Shut down"};
    frame(confirming ? (selected == SETTING_SHUTDOWN ? "Shut down?" : "Restart?") : "Settings");
    if (confirming) {
        row(28, 28, "Cancel", 276, !proceed);
        row(56, 28, labels[selected], 276, proceed);
    } else {
        static unsigned first;
        first = list_first(first, selected, SETTING_COUNT, FILE_ROWS);

        char position[24];
        snprintf(position, sizeof position, "%u/%u", selected + 1, SETTING_COUNT);
        ui_text(308 - ui_width(position, true), 2, position, 296, true, WHITE);
        for (unsigned i = first; i < SETTING_COUNT && i < first + FILE_ROWS; ++i) {
            unsigned y = 28 + (i - first) * 28;
            bool toggle = i == SETTING_AUTOSTART;
            row(y, 28, labels[i], toggle ? 228 : 276, selected == i);
            if (toggle) {
                const char *value = autostart ? "On" : "Off";
                draw_ui_text(308 - ui_width(value, false), y + 10, value, 48, false, WHITE, true);
            }
        }
        if (selected == SETTING_AUTOSTART) note("Open the last game on power-up");
    }
    ui_hint(back_hint(), "A", confirming ? "Select" : selected == SETTING_AUTOSTART ? "Toggle" : "Open");
}

static void render_usb(unsigned selected, const char *status)
{
    static const char *const labels[] = {"Serial console", "File transfer", "USB off", "Save USB log"};
    frame("USB Tools");
    for (unsigned i = 0; i < sizeof labels / sizeof *labels; ++i)
        row(28 + i * 28, 28, labels[i], 276, selected == i);
    note(status);
    ui_hint(back_hint(), "A", "Select");
}

static void render_theme(unsigned selected, unsigned saved, bool save_failed)
{
    screen_set_theme(selected);
    frame("Theme");
    static unsigned start;
    start = list_first(start, selected, theme_count, THEME_ROWS);
    for (unsigned i = start; i < start + THEME_ROWS && i < theme_count; ++i) {
        unsigned y = 28 + (i - start) * 28;
        row(y, 28, themes[i].label, 216, i == selected);
        unsigned swatch = SWATCH + 2 * (i - start);
        rgb[swatch] = themes[i].ink;
        rgb[swatch + 1] = themes[i].accent;
        rect(274, y + 6, 18, 14, swatch);
        rect(277, y + 9, 12, 8, swatch + 1);
        if (i == saved) ui_circle(261, y + 13, 3, WHITE);
    }
    char position[32];
    snprintf(position, sizeof position, "%u / %u", selected + 1, theme_count);
    note(save_failed ? "Not saved. Check DATA." : position);
    ui_hint(ui_hint(back_hint(), "A", "Apply"), "< >", "Page");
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
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
        // V90: one halfword store per pixel. An odd pitch can misalign alternate rows.
        if (bytes == 2 && !((uintptr_t)dst & 1)) {
            uint16_t *row = (uint16_t *)dst;
            for (unsigned x = 0; x < WIDTH; ++x)
                row[x] = (uint16_t)native[pixels[y][x]];
            continue;
        }
#endif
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

bool screen_menu(unsigned selected, bool confirming, bool proceed, bool autostart)
{
    if (!fb)
        return false;
    render_menu(selected, confirming, proceed, autostart);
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
    rect(289, 8, 21, 10, WHITE);
    rect(291, 10, 17, 6, INK);
    rect(310, 11, 2, 4, WHITE);
    if (bars < 0) ui_text(296, 4, "?", 12, true, WHITE);
    else rect(292, 11, bars * 3, 4, WHITE);
    if (charging || bars == 0) ui_text(278, 4, charging ? "+" : "!", 10, true, CITRUS);
}

static void render_adjustment(const char *title, int level, int maximum, const char *status)
{
    frame(title);
    if (level >= 0) {
        char value[24];
        snprintf(value, sizeof value, "%d%%", level * 100 / maximum);
        ui_text(12, 84, value, 296, false, WHITE);
        rect(12, 117, 296, 8, MUTED);
        rect(12, 117, level * 296 / maximum, 8, CITRUS);
        ui_hint(back_hint(), "< >", "Adjust");
    } else back_hint();
    note(status);
}

static void render_display(int percent)
{
    render_adjustment("Brightness", percent, 100, percent < 0 ? "Backlight unavailable" : NULL);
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
    render_adjustment("Sound", level, SOUND_MAX, status);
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
    frame(view == APPS_ADD ? "Add apps" : view == APPS_ACTIONS ? "App options" :
          view == APPS_MANUAL ? "App help" : view == APPS_RESULT ? "App output" : "Apps");
    battery_icon(charge, charging);
    unsigned x = back_hint();
    if (view == APPS_ACTIONS || view == APPS_MANUAL || view == APPS_RESULT) {
        const struct app_entry *app = &apps[selected];
        ui_text(12, 29, app->title, 296, false, WHITE);
        if (view == APPS_ACTIONS) {
            row(68, 28, app->favorite ? "Remove favorite" : "Add favorite", 276, action == 0);
            row(96, 28, "Help", 276, action == 1);
            if (detail) row(124, 28, "Last output", 276, action == 2);
            ui_hint(x, "A", "Select");
        } else {
            if (view == APPS_RESULT) file_text(16, 73, status, APP_DESCRIPTION - 1, CITRUS);
            for (unsigned i = 0; i < scroll && *detail; ++i)
                detail = detail_line(detail, NULL);
            for (unsigned y = detail_y(view); *detail && y <= 202; y += 14) {
                char line[APP_DESCRIPTION];
                detail = detail_line(detail, line);
                file_text(16, y, line, APP_DESCRIPTION - 1, WHITE);
            }
            if (scroll || *detail) ui_hint(x, "Up/Dn", "Scroll");
        }
        return;
    }
    if (view == APPS_ADD) {
        ui_text(12, 36, "DATA/Apps", 296, false, WHITE);
        ui_text(12, 72, "Use MTP or a card reader.", 296, true, WHITE);
        ui_text(12, 96, "Copy a musl .ipk, a .sh script or", 296, true, WHITE);
        ui_text(12, 116, "a folder containing launch.sh.", 296, true, WHITE);
        ui_hint_at(12, 145, "Y", "Scan in Apps");
        note("Only run apps you trust.");
        return;
    }
    if (!count) {
        ui_text(22, 70, "No apps yet", 276, false, WHITE);
        note(status ? status : "Copy apps to DATA/Apps");
        ui_hint(ui_hint(x, "A", "Add apps"), "Y", "Scan");
        return;
    }
    static unsigned first;
    first = list_first(first, selected, count, APP_ROWS);
    for (size_t i = first; i < first + APP_ROWS && i < count; ++i) {
        unsigned y = 28 + (i - first) * 28;
        row(y, 28, apps[i].title, 226, i == selected);
        app_icon(286, y+6, apps[i].icon, WHITE);
        if (apps[i].favorite) ui_text(265, y+5, "*", 15, true, CITRUS);
    }
    note_at(174, status ? status : apps[selected].description);
    unsigned more = ui_hint_at(12, 195, "Select", "Options");
    if (count > APP_ROWS)
        ui_hint_at(ui_hint_at(more, 195, "< >", "Page"), 195, "L1/R1", "Initial");
    x = ui_hint(x, "A", "Run");
    x = ui_hint(x, "X", "Add apps");
    ui_hint(x, "Y", "Scan");
}

void screen_apps(const struct app_entry *apps, size_t count, size_t selected, enum apps_view view,
                 unsigned action, unsigned scroll, int charge, bool charging, const char *status, const char *detail)
{
    if (!fb)
        return;
    render_apps(apps, count, selected, view, action, scroll, charge, charging, status, detail);
    present();
}

static void document_text(const struct file_view *v)
{
    file_text(16, 41, v->document, 41, WHITE);
    if (v->dirty) file_text(271, 41, "Edited", 6, CITRUS);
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
static void filename_row(unsigned y, unsigned height, const char *name, unsigned limit, bool selected)
{
    char label[NAME_SIZE + 3];
    unsigned width = selected ? ui_width(name, false) : 0;
    if (width > limit) {
        unsigned room = limit - ui_width("...", false), head = 0;
        const char *end = name, *tail = name;
        while (*end) {
            const char *next = end;
            unsigned w = ui_glyph(ui_code(&next), false)->width;
            if (head + w > room / 2) break;
            head += w;
            end = next;
        }
        while (width > room - head)
            width -= ui_glyph(ui_code(&tail), false)->width;
        snprintf(label, sizeof label, "%.*s...%s", (int)(end - name), name, tail);
        name = label;
    }
    row(y, height, name, limit, selected);
}

static void render_games(const struct file_view *v)
{
    rect(0, 0, WIDTH, HEIGHT, INK);
    battery_icon(v->charge, v->charging);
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
            ui_text(12, 1, title, 264, true, WHITE);
            if (*end) ui_text(12, 16, end, 296, true, WHITE);
            top = 48; height = 24;
        } else ui_text(12, 2, v->folder, 260, true, WHITE);
    }
    for (unsigned i = 0; i < v->count; ++i) {
        const char *label = v->rows[i].name;
        unsigned y = top + height*i;
        if (v->home || v->options) row(y, height, label, 276, i == v->selected);
        else filename_row(y, height, label, 276, i == v->selected);
    }
    if (!v->count) ui_text(22, 70, "No games", 276, false, WHITE);
    if (v->notice) note(v->notice);
    else if (v->options && v->count && ui_width(v->rows[v->selected].name, false) > 276)
        ui_text(12, 195, v->rows[v->selected].name, 296, true, WHITE);
    unsigned x = v->home ? 12 : back_hint();
    if (v->options) {
        x = ui_hint(x, "A", v->selected < 4 ? "Change" : "Select");
        ui_hint(x, "Start", "Save");
    } else {
        if (v->count) x = ui_hint(x, "A", "Open");
        if (v->count && (!v->home || v->console)) x = ui_hint(x, "X", "Options");
        if (!v->home) ui_hint(x, "Y", "Scan");
    }
}

void screen_files(const struct file_view *v)
{
    if (v->games) {
        render_games(v);
        present();
        return;
    }
    static const char *const titles[] = {"Explorer", "New file", "New folder", "Rename", "Editor"};
    if (v->mode == BROWSE) {
        frame(v->folder);
        if (v->previous) ui_text(276, 2, "<", 16, true, WHITE);
        if (v->more) ui_text(296, 2, ">", 16, true, WHITE);
        for (unsigned i = 0; i < v->count; ++i) {
            unsigned y = 28 + 26*i;
            const struct file_row *item = &v->rows[i];
            filename_row(y, 26, item->name, 190, v->selected == i);
            char size[24] = "Folder";
            if (!item->folder)
                snprintf(size, sizeof size, "%llu B", (unsigned long long)item->size);
            unsigned width = ui_width(size, true);
            if (width <= 82) ui_text(308-width, y+4, size, 82, true, WHITE);
            else file_text(308 - 6*strlen(size), y+10, size, sizeof size, WHITE);
        }
        if (!v->count)
            ui_text(22, 70, v->more ? "Right for more" : "Empty folder", 276, false, WHITE);
        if (v->notice) note_at(179, v->notice);
        else if (v->count && ui_width(v->rows[v->selected].name, false) > 190)
            file_text(12, 186, v->rows[v->selected].name, 49, WHITE);
        unsigned more = v->count ? ui_hint_at(12, 195, "Select", "Rename") : 12;
        if (v->previous || v->more) ui_hint_at(more, 195, "< >", "Page");
        unsigned x = back_hint();
        if (v->count) x = ui_hint(x, "A", "Open");
        x = ui_hint(x, "X", v->count ? "File" : "New file");
        ui_hint(x, "Y", v->count ? "Folder" : "New folder");
    } else {
        frame(titles[v->mode]);
        if (v->mode == EDIT) {
            document_text(v);
            if (v->discard) {
                ui_text(12, 134, "Discard changes?", 296, false, WHITE);
                ui_hint(ui_hint(12, "B", "Keep editing"), "A", "Discard");
                present();
                return;
            }
        } else {
            unsigned first = v->cursor > 45 ? v->cursor - 45 : 0;
            file_text(16, 65, v->input + first, 48, WHITE);
            rect(16 + 6*(v->cursor - first), 73, 6, 2, CITRUS);
        }
        if (v->notice) note_at(101, v->notice);
        else if (v->mode == EDIT && v->moving)
            ui_hint_at(ui_hint_at(12, 101, "D-pad", "Move cursor"), 101, "Select", "Keyboard");
        else {
            unsigned x = ui_hint_at(12, 101, "L1", "Shift");
            x = ui_hint_at(x, 101, "R1", "Del");
            if (v->mode == EDIT)
                ui_hint_at(ui_hint_at(x, 101, "X", "Line"), 101, "Select", "Nav");
            else ui_hint_at(x, 101, "L2/R2", "Move cursor");
        }
        for (unsigned y = 0; y < KEY_ROWS; ++y)
            for (unsigned x = 0; x < KEY_COLS; ++x) {
                bool on = v->x == x && v->y == y;
                unsigned cx = 27 + x*24, cy = 132 + y*23;
                if (on) ui_circle(cx, cy, 10, CITRUS);
                char key[] = {v->keys[y][x], 0};
                if (*key == ' ') rect(cx-5, cy, 10, 1, on ? INK : WHITE);
                else draw_ui_text(cx-ui_width(key, true)/2, cy, key, 20, true,
                                  on ? INK : WHITE, true);
            }
        unsigned x = ui_hint(back_hint(), "A", "Type");
        x = ui_hint(x, "Y", "Space");
        ui_hint(x, "Start", v->mode == EDIT ? "Save" : "OK");
    }
    present();
}

static void render_guide(unsigned page)
{
    frame(page ? "Files    2/2" : "Controls    1/2");
    if (!page) {
        ui_hint_at(12, 42, "D-pad", "Move through lists");
        ui_hint_at(ui_hint_at(12, 70, "A", "Open"), 70, "B", "Back");
        ui_hint_at(12, 98, "Select", "App options");
        ui_hint_at(12, 126, "Start", "Open shutdown menu on Home");
        ui_hint_at(12, 154, "Center", "Toggle the screen");
    } else {
        static const char *const tips[] = {
            "MP3s go in DATA/Music.", "Copy apps to DATA/Apps.",
            "Use MTP or a card reader.", "Shut down before removing",
            "the card. Wait for the safe signal.",
        };
        for (unsigned i = 0; i < sizeof tips / sizeof *tips; ++i)
            ui_text(12, 42 + i * 28, tips[i], 296, true, WHITE);
    }
    ui_hint(back_hint(), "< >", "Page");
}

bool screen_guide(unsigned page)
{
    render_guide(page);
    return present();
}

static void welcome_handheld(void)
{
    // Match the near-vertical front silhouette of the open V90 (66 × 120).
    rect(223, 65, 58, 4, CITRUS);
    rect(221, 67, 62, 3, CITRUS);
    rect(219, 69, 66, 50, CITRUS);
    rect(224, 116, 56, 2, EDGE);
    rect(225, 72, 54, 42, INK);
    rect(228, 75, 48, 36, MUTED);
    file_text(240, 88, "Flip", 4, WHITE);
    rect(240, 99, 23, 1, CITRUS);

    // The full-width hinge touches both shells; its seams are the only breaks.
    rect(219, 119, 66, 6, EDGE);
    rect(222, 120, 60, 2, CITRUS);
    rect(228, 120, 1, 4, EDGE);
    rect(250, 120, 1, 4, EDGE);
    rect(274, 120, 1, 4, EDGE);
    rect(219, 125, 66, 56, CITRUS);
    rect(223, 181, 58, 4, CITRUS);
    rect(223, 128, 58, 36, EDGE);
    rect(224, 129, 56, 34, CITRUS);
    rect(232, 134, 6, 18, BEZEL);
    rect(226, 140, 18, 6, BEZEL);
    rect(234, 142, 2, 2, EDGE);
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
}

static void render_welcome(unsigned page, bool clean_install)
{
    static const char *const section[] = {"First boot", "Controls", "Home", "SD card setup"};
    frame(section[page]);
    for (unsigned i = 0; i < WELCOME_PAGES; ++i)
        ui_circle(265 + i * 12, 12, 3, i == page ? CITRUS : MUTED);
    switch (page) {
    case 0:
        ui_text(12, 91, "Welcome to Flip", 204, false, WHITE);
        ui_text(12, 122, "For the original V90", 204, true, WHITE);
        welcome_handheld();
        break;
    case 1:
        ui_badge(12, 47, "D-pad");
        ui_text(12, 75, "Move up or down the list.", 296, true, WHITE);
        ui_badge(12, 111, "Center");
        ui_text(12, 139, "Turn the screen off or on.", 296, true, WHITE);
        note("Screen off keeps the V90 running.");
        break;
    case 2:
        ui_text(12, 42, "Apps", 296, false, WHITE);
        ui_text(12, 70, "Music, Explorer and Terminal", 296, true, WHITE);
        ui_text(12, 107, "Settings", 296, false, WHITE);
        ui_text(12, 135, "Display, sound, USB and power", 296, true, WHITE);
        note("Add games to DATA/ROMs.");
        break;
    case 3:
        if (clean_install) {
            ui_text(12, 54, "Erase old DATA?", 296, false, WHITE);
            ui_text(12, 96, "This deletes files on the SD card.", 296, true, WHITE);
            ui_text(12, 119, "Back up your files before setup.", 296, true, WHITE);
            note("Flip will set up swap and DATA.");
            ui_hint(back_hint(), "A", "Erase and set up");
            return;
        }
        ui_text(12, 55, "Set up DATA", 296, false, WHITE);
        ui_text(12, 92, "Use free space on the SD card.", 296, true, WHITE);
        ui_text(12, 131, "Wait for the safe message before", 296, true, WHITE);
        ui_text(12, 152, "switching the V90 off and on.", 296, true, WHITE);
        break;
    }
    ui_hint(page ? back_hint() : 12, "A", page == WELCOME_PAGES - 1 ? "Set up SD card" : "Continue");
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
        "Preparing storage", "Formatting DATA", "Formatting DATA", "SD card ready",
        "One step left", "Setup incomplete", "SD card still busy",
    };
    static const char *const detail[] = {
        "Checking the SD card", "Home will open next",
        "Saving your setup", "Switch off, then on",
        "Switch off, then on", "Switch off, then on", "Trying to save again",
    };
    bool safe = stage == SETUP_READY || stage == SETUP_CONTINUE || stage == SETUP_RETRY;
    frame("SD card setup");
    ui_text(12, 72, headline[stage], 296, false, WHITE);
    ui_text(12, 109, detail[stage], 296, false, CITRUS);
    if (safe)
        ui_text(12, 150, stage == SETUP_READY ? "Next boot opens Home." :
                "Setup will retry on next boot.", 296, true, WHITE);
    ui_text(12, 216, safe ? "Safe to switch off now" : "Keep the V90 switched on", 296, true, WHITE);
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
    ui_text(12, 106, line, 296, ui_width(line, false) > 296, WHITE);
    return present();
}

bool screen_music_library(const char *const titles[MUSIC_LIBRARY_ROWS], unsigned first, unsigned selected,
                          unsigned total, const char *album, const char *notice)
{
    frame("Music");
    if (total) {
        char count[32];
        snprintf(count, sizeof count, "%u / %u", selected + 1, total);
        ui_text(308-ui_width(count, true), 2, count, 150, true, WHITE);
        for (unsigned i = 0; i < MUSIC_LIBRARY_ROWS && titles[i]; ++i)
            row(28 + i * 28, 28, titles[i], 276, first + i == selected);
        note_at(174, notice ? notice : album);
        ui_hint_at(12, 195, "< >", "Change album");
        ui_hint(ui_hint(back_hint(), "A", "Play"), "Start", "Options");
    } else {
        ui_text(22, 70, "No tracks", 276, false, WHITE);
        note(notice ? notice : "Copy MP3s to DATA/Music");
        back_hint();
    }
    return present();
}

static void clock_text(bool right, unsigned seconds)
{
    char label[8];
    if (seconds > 5999) seconds = 5999;
    snprintf(label, sizeof label, "%02u:%02u", seconds / 60, seconds % 60);
    ui_text(right ? 308-ui_width(label, true) : 12, 168, label, 60, true, WHITE);
}

bool screen_music_now(const char *title, const char *artist, unsigned index,
                      unsigned total, unsigned elapsed, unsigned length, bool paused,
                      bool shuffle)
{
    frame("Music");
    rect(12, 39, 46, 34, CITRUS);
    rect(16, 44, 38, 17, INK);
    ui_circle(25, 52, 4, WHITE);
    ui_circle(45, 52, 4, WHITE);
    rect(31, 51, 8, 2, MUTED);
    rect(22, 67, 26, 4, INK);
    ui_text(70, 45, paused ? "Paused" : "Now playing", 170, false, WHITE);
    if (shuffle) ui_text(248, 49, "Shuffle", 62, true, CITRUS);
    // A scrolling window must keep the same font as wider letters enter.
    bool compact = strlen(title) >= TITLE_CELLS || ui_width(title, false) > 296;
    ui_text(12, 89, title, 296, compact, WHITE);
    ui_text(12, 117, artist, 296, true, WHITE);
    rect(12, 154, 296, 6, MUTED);
    if (length) {
        unsigned progress = 296u * (uint64_t)(elapsed < length ? elapsed : length) / length;
        rect(12, 154, progress, 6, CITRUS);
        clock_text(true, length);
    }
    clock_text(false, elapsed);
    char position[28];
    snprintf(position, sizeof position, "%u / %u", index + 1, total);
    ui_text(160 - ui_width(position, true)/2, 168, position, 150, true, WHITE);
    unsigned x = ui_hint(12, "B", "Library");
    x = ui_hint(x, "A", paused ? "Resume" : "Pause");
    ui_hint(x, "< >", "Track");
    return present();
}

bool screen_music_options(unsigned selected, bool shuffle)
{
    frame("Music options");
    row(28, 28, shuffle ? "Shuffle on" : "Shuffle off", 276, selected == 0);
    row(56, 28, "Button mapping", 276, selected == 1);
    ui_hint(back_hint(), "A", "Select");
    return present();
}

static void render_music_mapping(const char *const labels[8], unsigned selected, bool save_failed)
{
    frame("Button mapping");
    ui_text(62, 33, "Tap", 116, true, WHITE);
    ui_text(190, 33, "Hold", 116, true, WHITE);
    static const char *const keys[] = {"L1", "R1", "L2", "R2"};
    for (unsigned k = 0; k < 4; ++k) {
        unsigned y = 58 + 32 * k;
        ui_badge(12, y+4, keys[k]);
        for (unsigned g = 0; g < 2; ++g) {
            unsigned column = 62 + g * 128;
            unsigned slot = 2 * k + g;
            bool focus = selected == slot;
            if (focus) ui_pill(column-9, y, 122, 26);
            draw_ui_text(column, y+13, labels[slot], 107, true, focus ? INK : WHITE, true);
        }
    }
    if (save_failed) note("Not saved. Check DATA.");
    unsigned x = ui_hint(12, "B", save_failed ? "Retry" : "Back");
    x = ui_hint(x, "A", "Change");
    ui_hint(x, save_failed ? "Start" : "X", save_failed ? "Discard" : "Defaults");
}

bool screen_music_mapping(const char *const labels[8], unsigned selected, bool save_failed)
{
    render_music_mapping(labels, selected, save_failed);
    return present();
}

static void preview_home(unsigned selected, int charge, bool charging, bool data_refused)
{
    struct file_view v = {.games = true, .home = true,
        .count = 6, .selected = selected, .console = selected >= 1 && selected <= 3,
        .charge = charge, .charging = charging,
        .notice = data_refused ? "DATA unavailable" : NULL};
    const char *names[] = {"Recently Played", "Game Boy", "Game Boy Advance", "Game Boy Color", "Apps", "Settings"};
    for (unsigned i = 0; i < v.count; ++i) strcpy(v.rows[i].name, names[i]);
    render_games(&v);
}

int screen_preview(const char *state, const char *path)
{
    if (!strcmp(state, "settings"))
        render_menu(0, false, false, false);
    else if (!strcmp(state, "autostart"))
        render_menu(SETTING_AUTOSTART, false, false, true);
    else if (!strcmp(state, "restart"))
        render_menu(SETTING_RESTART, false, false, false);
    else if (!strcmp(state, "shutdown"))
        render_menu(SETTING_SHUTDOWN, false, false, false);
    else if (!strcmp(state, "usb"))
        render_usb(0, "Serial requires a trusted host.");
    else if (!strcmp(state, "home"))
        preview_home(0, 4, false, false);
    else if (!strcmp(state, "home-data-refused"))
        preview_home(0, 4, false, true);
    else if (!strcmp(state, "home-empty"))
        preview_home(0, 0, false, false);
    else if (!strcmp(state, "home-unknown"))
        preview_home(0, -1, false, false);
    else if (!strcmp(state, "home-charging"))
        preview_home(0, 4, true, false);
    else if (!strcmp(state, "home-apps"))
        preview_home(4, 4, false, false);
    else if (!strcmp(state, "home-games"))
        preview_home(2, 4, false, false);
    else if (!strcmp(state, "sound"))
        render_sound(SOUND_DEFAULT, "Use the wheel for fine control.");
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
        struct file_view v = {.games = true, .options = options,
            .folder = options ? "Dragon Warrior I & II - The Legendary Adventure.gb" : "Game Boy",
            .count = 6, .selected = options ? 4 : 1, .charge = 4};
        const char *titles[] = {"Alleyway", "Dragon Warrior I & II", "Kirby's Dream Land", "Super Mario Land", "Tetris", "The Legend of Zelda"};
        const char *rows[] = {"Core: * Gambatte", "BIOS: * DATA/BIOS", "Display: * Soft aspect", "CPU: System (core)", "Save options", "Reset to defaults"};
        for (unsigned i = 0; i < v.count; ++i) strcpy(v.rows[i].name, options ? rows[i] : titles[i]);
        render_games(&v);
    }
    else if (!strcmp(state, "games-empty"))
        render_games(&(struct file_view){.folder = "Game Boy", .charge = 4});
    else if (!strcmp(state, "welcome-clean"))
        render_welcome(3, true);
    else if (!strcmp(state, "editor")) {
        static const char keys[KEY_ROWS][KEY_COLS + 1] = {
            "1234567890-=", "qwertyuiop[]", "asdfghjkl;'\\", "zxcvbnm,./` "};
        struct file_view v = {0};
        v.mode = EDIT;
        v.length = v.cursor = 5;
        v.dirty = true;
        v.keys = keys;
        v.x = 4;
        v.y = 2;
        strcpy(v.document, "notes.txt");
        strcpy(v.input, "Music");
        screen_files(&v);
    }
    else if (!strcmp(state, "explorer")) {
        // Avoid embedding a full zero-padded editor buffer in every binary.
        struct file_view v = {0};
        v.folder = "DATA";
        v.count = 3;
        v.selected = 1;
        strcpy(v.rows[0].name, "Apps");
        strcpy(v.rows[1].name, "Music");
        strcpy(v.rows[2].name, "notes.txt");
        v.rows[0].folder = v.rows[1].folder = true;
        v.rows[2].size = 128;
        screen_files(&v);
    }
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
        preview_home(0, 4, false, false);
    }
    else if (!strcmp(state, "setup-finalize"))
        render_setup(SETUP_FORMAT_BEFORE);
    else if (!strcmp(state, "setup-ready"))
        render_setup(SETUP_READY);
    else if (!strcmp(state, "music-library")) {
        const char *const tracks[] = {"All Star", "Night Drive", "Sunday Morning",
            "Flower in a Hurricane", "The Last Track"
        };
        screen_music_library(tracks, 0, 0, MUSIC_LIBRARY_ROWS, "Music", NULL);
    }
    else if (!strcmp(state, "music-playing"))
        screen_music_now("Música del mar", "Luna Azul", 0, 3, 55, 200, false, false);
    else if (!strcmp(state, "music-options"))
        screen_music_options(1, false);
    else if (!strcmp(state, "music-mapping")) {
        const char *const defaults[] = {"Prev track", "Back 5 sec",
            "Next track", "Fwd 5 sec", "Shuffle", "Prev album",
            "Play / pause", "None"};
        render_music_mapping(defaults, 3, false);
    }
    else if (!strcmp(state, "confirm"))
        render_menu(SETTING_SHUTDOWN, true, true, false);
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
