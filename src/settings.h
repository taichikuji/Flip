#ifndef FLIP_SETTINGS_H
#define FLIP_SETTINGS_H

#include "game-files.h"

#define OLD_VOLUME DATA "/.flip-volume-percent"
#define OLD_THEME DATA "/.flip-theme"
#define SETTINGS DATA "/.flip-launch-config"
enum { SETTINGS_LIMIT = 2048, VALUE_SIZE = 32 };

// A missing file alone enables legacy import. Never fill gaps in a new file
// from old preferences, especially an old Boot to Game marker.
static inline int settings_read(char *buf)
{
    FILE *f = read_file(SETTINGS);
    if (!f) return errno == ENOENT ? 0 : -1;
    size_t n = fread(buf, 1, SETTINGS_LIMIT + 1, f);
    bool ok = !ferror(f) && n <= SETTINGS_LIMIT && !memchr(buf, 0, n);
    if (fclose(f) || !ok) return -1;
    buf[n] = 0;
    return 1;
}

static inline bool legacy_value(const char *file, char *value)
{
    FILE *f = read_file(file);
    if (!f) return errno == ENOENT || errno == ELOOP || errno == EINVAL;
    if (!strcmp(file, AUTOSTART)) {
        strcpy(value, "1");
        return !fclose(f);
    }
    char line[VALUE_SIZE];
    size_t n = fread(line, 1, sizeof line, f);
    bool ok = !ferror(f);
    if (fclose(f) || !ok) return false;
    if (n > 1 && n < sizeof line && line[n-1] == '\n' &&
        !memchr(line, 0, n) && !memchr(line, '\n', n-1)) {
        line[n-1] = 0;
        strcpy(value, line);
    }
    return true;
}

static inline bool setting_get(const char *key, const char *legacy, char *value)
{
    if (access(MOUNTED, F_OK)) return false;
    char buf[SETTINGS_LIMIT + 1];
    int status = settings_read(buf);
    *value = 0;
    if (!status) return legacy && legacy_value(legacy, value) && *value;
    if (status < 0) return false;
    size_t n = strlen(key);
    char *next;
    for (char *s = strtok_r(buf, "\n", &next); s; s = strtok_r(NULL, "\n", &next)) {
        if (strncmp(s, key, n) || s[n] != '=') continue;
        char *v = s + n + 1;
        size_t len = strlen(v);
        if (len && v[len - 1] == '\r') v[len - 1] = 0;
        if (strlen(v) < VALUE_SIZE) strcpy(value, v);
    }
    return *value != 0;
}

static inline int setting_number(const char *key, const char *legacy, int fallback)
{
    char v[VALUE_SIZE];
    if (!setting_get(key, legacy, v) || (*v == '0' && v[1]) ||
        strlen(v) > 5 || v[strspn(v, "0123456789")]) return fallback;
    return atoi(v);
}

static inline bool autostart_enabled(void)
{
    return setting_number("autostart", AUTOSTART, 0) == 1;
}

bool save_number(const char *key, int number);

#endif
