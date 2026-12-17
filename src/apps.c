/* DATA stays noexec; a selected script is read by an unprivileged shell. */
#include "apps.h"
#include "app-profile.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <poll.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static bool valid_name(const char *name)
{
    size_t len = strlen(name);
    if (!len || len >= APP_FILENAME || name[0] == '.')
        return false;
    for (const unsigned char *p = (const unsigned char *)name; *p; ++p)
        if (*p < 32 || *p == 127 || *p == '/' || *p == '\\')
            return false;
    return true;
}

static int open_regular(int folder, const char *name)
{
    int fd = openat(folder, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return -1;
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode)) {
        close(fd);
        return -1;
    }
    return fd;
}

static bool script_name(const char *name)
{
    size_t n = strlen(name);
    return n > 3 && !strcasecmp(name + n - 3, ".sh");
}

static bool ipk_name(const char *name)
{
    size_t n = strlen(name);
    return n > 4 && !strcasecmp(name + n - 4, ".ipk");
}

static int open_bundle(int folder, const char *name)
{
    return openat(folder, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
}

static void label(char *dst, size_t capacity, const char *src, size_t len)
{
    // Never pass terminal/control bytes or partial UTF-8 to the 5×7 font.
    size_t n = 0;
    for (size_t i = 0; i < len && n < capacity - 1; ++i) {
        const unsigned char c = src[i];
        if ((c & 0xc0) != 0x80)
            dst[n++] = c >= 32 && c < 127 ? (char)c : '?';
    }
    dst[n] = 0;
}

static void read_entry(int fd, const char *name, bool bundle, struct app_entry *entry)
{
    *entry = (struct app_entry){.bundle = bundle};
    strcpy(entry->filename, name);
    if (!bundle && ipk_name(name)) {
        entry->ipk = true;
        entry->icon = APP_TOOL;
        label(entry->title, sizeof entry->title, name, strlen(name) - 4);
        strcpy(entry->description, "MiyooCFW musl package");
        return; // Browsing never inflates packages.
    }
    label(entry->title, sizeof(entry->title), name, strlen(name) - (bundle ? 0 : 3));
    strcpy(entry->description, bundle ? "Folder app" : "Shell shortcut");

    // Headers are optional plain comments. Only read complete lines from
    // the first KiB, and stop at the first line of actual shell code.
    char header[1024];
    ssize_t size = read(fd, header, sizeof header);
    for (char *line = header; size > 0;) {
        char *end = memchr(line, '\n', (size_t)size);
        if (!end)
            break;
        char *next = end + 1;
        size -= next - line;
        *end = 0;
        if (end > line && end[-1] == '\r')
            *--end = 0;
        while (*line == ' ' || *line == '\t')
            ++line;
        if (*line && *line != '#')
            break;
        static const char title[] = "# flip-title: ";
        static const char description[] = "# flip-description: ";
        if (!strncmp(line, title, sizeof title - 1) && line[sizeof title - 1])
            label(entry->title, sizeof(entry->title), line + sizeof title - 1,
                  strlen(line + sizeof title - 1));
        else if (!strncmp(line, description, sizeof description - 1) && line[sizeof description - 1])
            label(entry->description, sizeof(entry->description),
                  line + sizeof description - 1, strlen(line + sizeof description - 1));
        else if (!strcmp(line, "# flip-icon: music"))
            entry->icon = APP_MUSIC;
        else if (!strcmp(line, "# flip-icon: tool"))
            entry->icon = APP_TOOL;
        else if (!strcmp(line, "# flip-icon: terminal"))
            entry->icon = APP_TERMINAL;
        line = next;
    }
}

static int app_order(const void *a, const void *b)
{
    const struct app_entry *first = a, *second = b;
    int order = strcasecmp(first->title, second->title);
    return order ? order : strcmp(first->filename, second->filename);
}

size_t apps_scan(int folder, struct app_entry entries[APP_LIMIT])
{
    int fd = openat(folder, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0)
        return 0;
    DIR *dir = fdopendir(fd);
    if (!dir) {
        close(fd);
        return 0;
    }
    size_t n = 0;
    for (struct dirent *entry; n < APP_LIMIT && (entry = readdir(dir));) {
        const char *name = entry->d_name;
        if (!valid_name(name))
            continue;
        // A bundle is one real folder deep, with a fixed entry point.
        int bundle = open_bundle(folder, name);
        int script = bundle >= 0 ? open_regular(bundle, "launch.sh") :
                     (script_name(name) || ipk_name(name)) ? open_regular(folder, name) : -1;
        if (bundle >= 0)
            close(bundle);
        if (script >= 0) {
            struct app_entry *app = &entries[n++];
            read_entry(script, name, bundle >= 0, app);
            close(script);
            struct app_profile profile;
            app_profile_sd(name, !app->ipk, &profile);
            if (profile.title[0]) strcpy(app->title, profile.title);
            if (profile.description[0]) strcpy(app->description, profile.description);
        }
    }
    closedir(dir);
    qsort(entries, n, sizeof(entries[0]), app_order);
    return n;
}

#define PREFS ".flip-apps"

void apps_load(int folder, struct app_entry *apps, size_t count, char last[APP_FILENAME])
{
    last[0] = 0;
    int fd = open_regular(folder, PREFS);
    if (fd < 0)
        return;
    FILE *file = fdopen(fd, "r");
    if (!file) {
        close(fd);
        return;
    }
    // Empty identity is built-in Music. Other identities are raw SD names.
    char line[APP_FILENAME + 2];
    for (unsigned i = 0; i < APP_LIMIT + 4 && fgets(line, sizeof line, file); ++i) {
        char *end = strchr(line, '\n');
        if (!end)
            break;
        *end = 0;
        if ((line[0] == '=' || line[0] == '+') && (!line[1] || valid_name(line + 1) ||
                !strcmp(line + 1, TERMINAL_ID) || !strcmp(line + 1, EXPLORER_ID))) {
            if (line[0] == '=')
                strcpy(last, line + 1);
            else
                for (size_t j = 0; j < count; ++j)
                    if (!strcmp(apps[j].filename, line + 1))
                        apps[j].favorite = true;
        }
    }
    fclose(file);
}

bool apps_save(int folder, const struct app_entry *apps, size_t count, const char *last)
{
    char temp[48];
    snprintf(temp, sizeof temp, ".flip-apps.%ld", (long)getpid());
    int fd = openat(folder, temp, O_WRONLY | O_CLOEXEC | O_CREAT | O_EXCL, 0644);
    if (fd < 0)
        return false;
    bool ok = dprintf(fd, "=%s\n", last) > 0;
    for (size_t i = 0; ok && i < count; ++i)
        if (apps[i].favorite)
            ok = dprintf(fd, "+%s\n", apps[i].filename) > 0;
    ok = ok && fsync(fd) == 0;
    if (close(fd) < 0)
        ok = false;
    // A failed save must not overwrite a previously valid settings file.
    if (ok && renameat(folder, temp, folder, PREFS) == 0) {
        if (fsync(folder) < 0)
            sync();
        return true;
    }
    unlinkat(folder, temp, 0);
    return false;
}

static int favorites_first(const void *a, const void *b)
{
    const struct app_entry *x = a, *y = b;
    if (x->favorite != y->favorite)
        return x->favorite ? -1 : 1;
    if (!x->filename[0] || !y->filename[0])
        return !!x->filename[0] - !!y->filename[0];
    if ((x->filename[0] == '/') != (y->filename[0] == '/'))
        return x->filename[0] == '/' ? -1 : 1;
    return app_order(a, b);
}

size_t apps_focus(struct app_entry *apps, size_t count, const char *last)
{
    qsort(apps, count, sizeof *apps, favorites_first);
    for (size_t i = 0; i < count; ++i)
        if (!strcmp(apps[i].filename, last))
            return i;
    return 0;
}

void app_manual(int folder, const struct app_entry *app, char out[APP_DETAIL])
{
    strcpy(out, app->description);
    if (!app->filename[0]) {
        strcpy(out, "Copy MP3s to DATA/Music. The shoulder buttons control playback. Open Music settings to remap them.");
        return;
    }
    if (!strcmp(app->filename, EXPLORER_ID)) {
        strcpy(out, "Browse DATA. X creates a file. Y creates a folder. Select renames. Turn USB file transfer off before editing.");
        return;
    }
    if (!strcmp(app->filename, TERMINAL_ID)) {
        strcpy(out, "D-pad picks a key. A types. L1 Shift. R1 Backspace. Start Enter. B hides the keyboard. Center exits.");
        return;
    }
    int fd;
    if (app->bundle) {
        int dir = open_bundle(folder, app->filename);
        if (dir < 0)
            return;
        fd = open_regular(dir, "help.txt");
        close(dir);
    } else {
        char name[APP_FILENAME + 1];
        strcpy(name, app->filename);
        strcpy(name + strlen(name) - (app->ipk ? 4 : 3), ".txt");
        fd = open_regular(folder, name);
    }
    if (fd < 0)
        return;
    char data[APP_DETAIL];
    ssize_t n = read(fd, data, sizeof data - 1);
    close(fd);
    if (n <= 0)
        return;
    for (ssize_t i = 0; i < n; ++i)
        if (data[i] == '\n' || data[i] == '\r' || data[i] == '\t')
            data[i] = ' ';
    label(out, APP_DETAIL, data, (size_t)n);
}

int app_wait(int pid, int reader, char out[APP_DETAIL])
{
    // musl reports a missing library before a potentially long list of
    // relocation errors. Keep that first diagnostic through tail rotation.
    char missing[128] = "";
    size_t kept = 0;
    int status;
    pid_t result = -1;
    bool exited = false;
    unsigned tail_reads = 0;
    out[0] = 0;
    // Read while waiting so verbose apps don't block; don't wait on orphaned writers.
    while (pid >= 0) {
        char chunk[512];
        ssize_t n = reader >= 0 ? read(reader, chunk, sizeof chunk) : 0;
        for (ssize_t i = 0; i < n; ++i) {
            unsigned char c = chunk[i];
            if (c == '\n' || (c >= 32 && c < 127)) {
                if (kept == APP_DETAIL - 1) {
                    out[kept] = 0;
                    const char *error = strstr(out, "Error loading shared library ");
                    if (!missing[0] && error && error < out + 128) {
                        size_t len = strcspn(error, "\n:");
                        snprintf(missing, sizeof missing, "%.*s", (int)len, error);
                    }
                    memmove(out, out + 128, kept - 128);
                    kept -= 128;
                }
                out[kept++] = (char)c;
            }
        }
        if (!exited) {
            result = waitpid(pid, &status, reader >= 0 ? WNOHANG : 0);
            if (result < 0 && errno != EINTR)
                break;
            exited = result == pid;
        }
        if (exited) {
            if (n <= 0 || ++tail_reads == 128)
                break;
        } else if (reader >= 0 && !n) {
            close(reader);
            reader = -1;
        } else if (reader >= 0 && n < 0) {
            struct pollfd input = {.fd = reader, .events = POLLIN};
            (void)poll(&input, 1, 100);
        }
    }
    if (reader >= 0)
        close(reader);
    while (kept && out[kept - 1] == '\n')
        --kept;
    out[kept] = 0;
    if (pid < 0 || result != pid)
        return -1;
    if (missing[0] && (!WIFEXITED(status) || WEXITSTATUS(status)))
        strcpy(out, missing);
    return WIFEXITED(status) ? WEXITSTATUS(status) :
           WIFSIGNALED(status) ? -WTERMSIG(status) - 1 : -1;
}

int app_run(int folder, const struct app_entry *app, char out[APP_DETAIL])
{
    out[0] = 0;
    if (!valid_name(app->filename) || (!app->bundle &&
        !(app->ipk ? ipk_name(app->filename) : script_name(app->filename))))
        return APP_UNREADABLE;
    int dir = app->bundle ? open_bundle(folder, app->filename) : folder;
    int script = dir < 0 ? -1 : open_regular(dir, app->bundle ? "launch.sh" : app->filename);
    int io[] = {-1, -1}, code = APP_UNREADABLE;
    if (script < 0)
        goto done;
    code = -1;
    if (pipe2(io, O_CLOEXEC) < 0 || fcntl(io[0], F_SETFL, O_NONBLOCK) < 0)
        goto done;

    struct app_profile profile;
    app_profile_sd(app->filename, !app->ipk, &profile);
    pid_t pid = fork();
    if (!pid) {
        // Pin both the directory and script; a refresh/name change cannot redirect execution.
        const uid_t app_uid = 1000;
        close(io[0]);
        if (dup2(io[1], STDOUT_FILENO) < 0 || dup2(io[1], STDERR_FILENO) < 0)
            _exit(126);
        if (app->ipk && !app->bundle) {
            // Keep tty1 on stdin and pass only the pinned archive on fd 3.
            if (dup2(script, 3) < 0 || fcntl(3, F_SETFD, 0) < 0)
                _exit(126);
            char *const args[] = {"flip-helper", NULL};
            char *const env[] = {"PATH=/bin:/usr/bin", NULL};
            execve("/bin/flip-helper", args, env);
            _exit(127);
        }
        if (fchdir(dir) || setgroups(0, NULL) || setgid(app_uid) ||
            setuid(app_uid) || getuid() != app_uid || geteuid() != app_uid ||
            getgid() != app_uid || getegid() != app_uid ||
            prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) || dup2(script, STDIN_FILENO) < 0 ||
            fcntl(STDIN_FILENO, F_SETFD, 0) < 0)
            _exit(126);
        const char *cwd = app_profile_cwd(&profile);
        if (cwd && chdir(cwd)) _exit(126);
        char *argv[APP_PROFILE_ARGS + 4] = {"sh", "-s", "--"};
        for (unsigned i = 0; i < profile.nargs; ++i) argv[i + 3] = profile.arg[i];
        char *const env[] = {"PATH=/bin:/usr/bin", "HOME=/tmp", NULL};
        execve("/bin/sh", argv, env);
        _exit(127);
    }
    close(io[1]);
    io[1] = -1;
    code = app_wait(pid, io[0], out);
    io[0] = -1;

done:
    if (script >= 0) close(script);
    if (app->bundle && dir >= 0) close(dir);
    if (io[0] >= 0) close(io[0]);
    if (io[1] >= 0) close(io[1]);
    return code;
}
