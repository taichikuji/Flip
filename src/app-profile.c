#define _POSIX_C_SOURCE 200809L
#include "app-profile.h"
#include "launch-config.h"

#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static FILE *open_profile(const char *dir, const char *name)
{
    size_t n = strlen(name);
    if (!n || n > 250 || *name == '.' || strchr(name, '/') || strchr(name, '\\')) return NULL;
    int folder = open(dir, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (folder < 0) return NULL;
    char file[256];
    snprintf(file, sizeof file, "%s.conf", name);
    int fd = openat(folder, file, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    close(folder);
    if (fd < 0) return NULL;
    struct stat st;
    FILE *f = !fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size <= 4096 ? fdopen(fd, "r") : NULL;
    if (!f) close(fd);
    return f;
}

static bool value(char *dst, size_t cap, const char *v)
{
    size_t n = strlen(v);
    if (!n || n >= cap) return false;
    for (size_t i = 0; i < n; ++i)
        if ((unsigned char)v[i] < 32 || (unsigned char)v[i] >= 127) return false;
    memcpy(dst, v, n + 1);
    return true;
}

static bool parse(FILE *f, struct app_profile *p, bool factory, bool args)
{
    char line[256];
    bool mode = false, parsed_args = false;
    while (fgets(line, sizeof line, f)) {
        if (!strchr(line, '\n') && !feof(f)) return false;
        char *key = config_trim(line);
        if (!*key || *key == '#') continue;
        char *v = strchr(key, '=');
        if (!v) return false;
        *v++ = 0;
        key = config_trim(key);
        v = config_trim(v);
        if (!strcmp(key, "title")) {
            if (!value(p->title, sizeof p->title, v)) return false;
        } else if (!strcmp(key, "description")) {
            if (!value(p->description, sizeof p->description, v)) return false;
        } else if (factory && !strcmp(key, "target")) {
            if ((strncmp(v, "/bin/", 5) && strncmp(v, "/etc/flip-", 10)) ||
                strstr(v, "/.") || !value(p->target, sizeof p->target, v)) return false;
        } else if (factory && !strcmp(key, "mode")) {
            if (strcmp(v, "system") && strcmp(v, "supervised")) return false;
            p->supervised = !strcmp(v, "supervised");
            mode = true;
        } else if (args && !strcmp(key, "cwd")) {
            if (!strcmp(v, "base")) p->cwd = APP_CWD_BASE;
            else if (!strcmp(v, "data")) p->cwd = APP_CWD_DATA;
            else if (!strcmp(v, "apps")) p->cwd = APP_CWD_APPS;
            else return false;
        } else if (args && !strcmp(key, "arg")) {
            if (!parsed_args) p->nargs = 0;
            parsed_args = true;
            if (p->nargs == APP_PROFILE_ARGS || !value(p->arg[p->nargs], APP_PROFILE_ARG, v))
                return false;
            ++p->nargs;
        } else return false;
    }
    return !ferror(f) && (!factory || (mode && p->target[0]));
}

static void user_profile(const char *dir, const char *name, bool args, struct app_profile *p)
{
    FILE *f = open_profile(dir, name);
    if (!f) return;
    struct app_profile edit = *p;
    if (parse(f, &edit, false, args)) *p = edit;
    fclose(f);
}

bool app_profile_builtin(const char *id, struct app_profile *p)
{
    *p = (struct app_profile){0};
    FILE *f = open_profile(FLIP_FACTORY_APPS, id);
    if (!f) return false;
    bool ok = parse(f, p, true, true);
    fclose(f);
    if (ok) user_profile(FLIP_USER_APPS, id, p->supervised, p);
    return ok;
}

void app_profile_sd(const char *name, bool script_options, struct app_profile *p)
{
    *p = (struct app_profile){0};
    user_profile(FLIP_USER_APPS "/SD", name, script_options, p);
}

const char *app_profile_cwd(const struct app_profile *p)
{
    static const char *const paths[] = {NULL, "/run/flip-data", "/run/flip-data/Apps"};
    return paths[p->cwd];
}
