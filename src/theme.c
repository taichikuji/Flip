#include "theme.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// Flip interpretations of the supplied swatches; adjusted for the 320×240 LCD.
const struct flip_theme themes[] = {
    {"mono",         "Mono",          0x000000, 0x303430, 0xf5f7f3, 0xf5f7f3},
    {"flip",         "Flip Original", 0x182720, 0x485b50, 0xfaf9e9, 0xd9ec86},
    {"absolutely",   "Absolutely",    0x211c1a, 0x503b33, 0xfff0e5, 0xf1a486},
    {"ayu",          "Ayu",           0x0b141f, 0x303f54, 0xf0f3f8, 0xffc475},
    {"catppuccin",   "Catppuccin",    0x1e1e2e, 0x45405e, 0xf0eaff, 0xcba6f7},
    {"dracula",      "Dracula",       0x282a36, 0x46465b, 0xf8f8f2, 0xff92d4},
    {"everforest",   "Everforest",    0x263230, 0x49594a, 0xf5edda, 0xb5ca8f},
    {"github",       "GitHub",        0x0d1117, 0x303d50, 0xf0f6fc, 0x79b8ff},
    {"gruvbox",      "Gruvbox",       0x28251e, 0x51483c, 0xfbf1c7, 0x9ac4b2},
    {"linear",       "Linear",        0x14141b, 0x35384f, 0xf2f1ff, 0xa2a8ff},
    {"lobster",      "Lobster",       0x0d1828, 0x323d56, 0xfff0ed, 0xff8a82},
    {"material",     "Material",      0x202728, 0x3e5052, 0xe9f7f5, 0x8ddad2},
    {"matrix",       "Matrix",        0x071109, 0x193b27, 0xd9ffe3, 0x47ff81},
    {"monokai",      "Monokai",       0x272822, 0x494b36, 0xf8f8e9, 0xd5d39a},
    {"night-owl",    "Night Owl",     0x011627, 0x263a52, 0xe9eff9, 0x8cc6f2},
    {"nord",         "Nord",          0x2e3440, 0x424e62, 0xeceff4, 0x98d0df},
    {"notion",       "Notion",        0x191919, 0x393e47, 0xf7f6f3, 0x82bdff},
    {"og",           "OG",            0x22232f, 0x405052, 0xf3f8f6, 0x50e1bf},
    {"one",          "One",           0x282c34, 0x3c4659, 0xf1f3f8, 0x83b9fc},
    {"oscurange",    "Oscurange",     0x141011, 0x432d23, 0xffeee0, 0xffb886},
    {"raycast",      "Raycast",       0x16181d, 0x4d353d, 0xfff1f0, 0xff8a89},
    {"rose-pine",    "Rose Pine",     0x191724, 0x49394c, 0xece8f6, 0xebbcba},
    {"sentry",       "Sentry",        0x20182e, 0x46365d, 0xfcf1ff, 0xbfa1ff},
    {"solarized",    "Solarized",     0x002b36, 0x344c50, 0xfdf6e3, 0xff967d},
    {"temple",       "Temple",        0x051813, 0x344832, 0xf6fbdc, 0xe5f85a},
    {"tokyo-night",  "Tokyo Night",   0x1a1b26, 0x363e59, 0xe9efff, 0x8eafff},
    {"vercel",       "Vercel",        0x080808, 0x2d3747, 0xf7f7f7, 0x62b5ff},
    {"vs-code-plus", "VS Code Plus",  0x1e1e1e, 0x364653, 0xf0f4f8, 0x6cc6fc},
    {"xcode",        "Xcode",         0x202128, 0x3e4261, 0xf0f2ff, 0x94a9ff},
};
const unsigned theme_count = sizeof(themes) / sizeof(*themes);

#define DATA_DIR "/run/flip-data"
#define DATA_MARKER "/run/flip-data.mounted"
#define THEME_FILE ".flip-theme"

int theme_find(const char *id)
{
    for (unsigned i = 0; i < theme_count; ++i)
        if (!strcmp(id, themes[i].id))
            return (int)i;
    return -1;
}

unsigned theme_read_at(int dir)
{
    int fd = openat(dir, THEME_FILE, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0)
        return 0;
    char value[32];
    struct stat st;
    ssize_t n = fstat(fd, &st) == 0 && S_ISREG(st.st_mode)
        ? read(fd, value, sizeof(value)) : -1;
    close(fd);
    if (n <= 1 || n >= (ssize_t)sizeof(value) || value[n - 1] != '\n'
        || memchr(value, '\0', (size_t)n))
        return 0;
    value[n - 1] = '\0';
    int index = theme_find(value);
    return index >= 0 ? (unsigned)index : 0;
}

bool theme_write_at(int dir, unsigned index)
{
    if (index >= theme_count)
        return false;
    char temp[48];
    int fd = -1;
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        snprintf(temp, sizeof(temp), ".flip-theme.%ld.%u", (long)getpid(), attempt);
        fd = openat(dir, temp, O_WRONLY | O_CLOEXEC | O_CREAT | O_EXCL, 0644);
        if (fd >= 0 || errno != EEXIST)
            break;
    }
    if (fd < 0)
        return false;
    // Keep the older selection intact if a write fails; only replace a full file.
    bool ok = dprintf(fd, "%s\n", themes[index].id) > 0 && fsync(fd) == 0;
    if (close(fd) < 0)
        ok = false;
    if (ok && renameat(dir, temp, dir, THEME_FILE) == 0) {
        // Some FAT implementations do not support syncing a directory.
        if (fsync(dir) != 0)
            sync();
        return true;
    }
    unlinkat(dir, temp, 0);
    return false;
}

static int data_directory(void)
{
    if (access(DATA_MARKER, F_OK) < 0)
        return -1;
    return open(DATA_DIR, O_RDONLY | O_CLOEXEC | O_DIRECTORY | O_NOFOLLOW);
}

unsigned theme_load(void)
{
    int dir = data_directory();
    if (dir < 0)
        return 0;
    unsigned index = theme_read_at(dir);
    close(dir);
    return index;
}

bool theme_save(unsigned index)
{
    int dir = data_directory();
    if (dir < 0)
        return false;
    bool ok = theme_write_at(dir, index);
    close(dir);
    return ok;
}
