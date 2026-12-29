#include "settings.h"
#include "theme.h"

struct change { const char *key, *value; bool migrating; };

static bool write_settings(FILE *out, void *ctx)
{
    struct change *change = ctx;
    char buf[SETTINGS_LIMIT + 1];
    int status = settings_read(buf);
    if (status < 0) return false;
    if (!status) {
        change->migrating = true;
        const char *keys[] = {"volume", "theme", "autostart"};
        const char *files[] = {OLD_VOLUME, OLD_THEME, AUTOSTART};
        for (unsigned i = 0; i < 3; ++i) {
            char v[VALUE_SIZE] = "";
            if (!legacy_value(files[i], v)) return false;
            if (*v && strcmp(keys[i], change->key)) fprintf(out, "%s=%s\n", keys[i], v);
        }
    } else {
        size_t n = strlen(change->key);
        char *next;
        for (char *s = strtok_r(buf, "\n", &next); s; s = strtok_r(NULL, "\n", &next))
            if (strncmp(s, change->key, n) || s[n] != '=') fprintf(out, "%s\n", s);
    }
    fprintf(out, "%s=%s\n", change->key, change->value);
    long size = ftell(out);
    return !ferror(out) && size > 0 && size <= SETTINGS_LIMIT;
}

static bool save_setting(const char *key, const char *value)
{
    if (!lock_data()) return false;
    struct change change = {key, value, false};
    int dir = open(DATA, O_DIRECTORY | O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    bool ok = dir >= 0 && atomic_save(SETTINGS, write_settings, &change);
    if (ok && fsync(dir)) {
        if (errno == EINVAL) sync(); // Some FAT implementations lack directory fsync.
        else ok = false;
    }
    // Retire the v1 files only after the new directory entry is durable.
    if (ok && change.migrating) {
        unlink(OLD_VOLUME);
        unlink(OLD_THEME);
        unlink(AUTOSTART);
    }
    if (dir >= 0) close(dir);
    rmdir(USB_LOCK);
    return ok;
}

bool save_number(const char *key, int number)
{
    char value[16];
    snprintf(value, sizeof value, "%d", number);
    return save_setting(key, value);
}

bool theme_save(unsigned index)
{
    return index < theme_count && save_setting("theme", themes[index].id);
}
