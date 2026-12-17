/* One directory page at a time. Never construct absolute paths from card data. */
#include "explorer.h"
#include "keypad.h"
#include "screen.h"
#include "theme.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <linux/fs.h>
#include <linux/msdos_fs.h>
#include <sys/ioctl.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

enum { MAX_DEPTH = 24, HISTORY = 64, SCAN_LIMIT = 128 };
#define DIRECTORY (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)
struct location {
    int fd;
    char name[NAME_SIZE];
    off_t start, back[HISTORY];
    unsigned page, selected;
};
static struct location path[MAX_DEPTH];
static unsigned depth;
static off_t next;
static struct file_view view;

static const char keys[2][KEY_ROWS][KEY_COLS + 1] = {
    {"1234567890-=", "qwertyuiop[]", "asdfghjkl;'\\", "zxcvbnm,./` "},
    {"!@#$%^&*()_+", "QWERTYUIOP{}", "ASDFGHJKL:\"|", "ZXCVBNM<>?~ "},
};

static const char *problem(int error)
{
    switch (error) {
    case EEXIST: case ENOTEMPTY: return "NAME ALREADY EXISTS";
    case ENOSPC: case EDQUOT: return "DATA FULL";
    case EACCES: case EPERM: case EROFS: return "PERMISSION DENIED OR READ ONLY";
    case ENAMETOOLONG: case EINVAL: return "INVALID NAME";
    case EILSEQ: return "NEEDS ASCII TEXT WITH LF NEWLINES";
    case ENOTSUP: return "UNSUPPORTED FILE TYPE";
    case EFBIG: return "TEXT LIMIT IS 16 KIB";
    case ESTALE: return "FILE CHANGED  SAVE CANCELLED";
    case ENOENT: return "ENTRY NO LONGER EXISTS";
    default: return "DATA ERROR";
    }
}

static bool visible(const char *name)
{
    return *name && *name != '.' && strcasecmp(name, "System Volume Information") &&
           strcasecmp(name, "$RECYCLE.BIN") && strcasecmp(name, "__MACOSX");
}

static bool hidden_attribute(int dir, const char *name)
{
    int fd = openat(dir, name, O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return false;
    unsigned attr;
    bool hidden = !ioctl(fd, FAT_IOCTL_GET_ATTRIBUTES, &attr) && (attr & (ATTR_HIDDEN | ATTR_SYS));
    close(fd);
    return hidden;
}

static bool valid(const char *name)
{
    size_t n = strlen(name);
    if (!visible(name) || n >= NAME_SIZE || name[0] == ' ' || name[n-1] == '.' ||
        name[n-1] == ' ' || strpbrk(name, "/\\:*?\"<>|")) return false;
    size_t base = strcspn(name, ".");
    if (base == 3 && (!strncasecmp(name, "CON", 3) || !strncasecmp(name, "PRN", 3) ||
                      !strncasecmp(name, "AUX", 3) || !strncasecmp(name, "NUL", 3))) return false;
    if (base == 4 && (!strncasecmp(name, "COM", 3) || !strncasecmp(name, "LPT", 3)) &&
        name[3] >= '1' && name[3] <= '9') return false;
    for (size_t i = 0; i < n; ++i)
        if ((unsigned char)name[i] < 32 || (unsigned char)name[i] > 126) return false;
    return true;
}

// SYSTEM contains only labels and filters here. RetroArch opens one .so later.
static struct system_entry {
    char key[32], title[64], formats[192];
} systems[70];
static unsigned total, current;

static bool read_systems(void)
{
    FILE *file = fopen("/usr/share/libretro/systems", "r");
    if (!file) return errno == ENOENT;
    while (total < 70) {
        struct system_entry *entry = &systems[total];
        if (fscanf(file, "%31s\t%63[^\t]\t%191s", entry->key, entry->title, entry->formats) != 3)
            break;
        ++total;
    }
    fclose(file);
    return total == 70;
}

static void system_page(void)
{
    unsigned first = current / FILE_ROWS * FILE_ROWS;
    view.systems = true;
    view.folder = "SYSTEM / CORE";
    view.previous = first > 0;
    view.more = first + FILE_ROWS < total;
    view.selected = current - first;
    view.count = 0;
    for (unsigned i = first; i < total && view.count < FILE_ROWS; ++i)
        strcpy(view.rows[view.count++].name, systems[i].title);
}

static bool cartridge(const char *name)
{
    const char *ext = strrchr(name, '.');
    if (!ext || ext == name || !ext[1]) return false;
    ++ext;
    const char *formats = total ? systems[current].formats : "gb|gbc";
    while (*formats) {
        size_t n = strcspn(formats, "|");
        if (n == strlen(ext) && !strncasecmp(formats, ext, n)) return true;
        formats += n;
        if (*formats) ++formats;
    }
    return false;
}

static void load_page(void)
{
    struct location *here = &path[depth];
    view.mode = BROWSE;
    view.folder = here->name;
    view.previous = here->page > 0;
    view.more = false;
    view.count = view.selected = 0;
    int fd = openat(here->fd, ".", DIRECTORY);
    if (fd < 0) { view.notice = problem(errno); return; }
    // d_off is an opaque 64-bit cookie. Reopen before seeking to avoid
    // sharing libc's directory buffer or truncating it to an ARM long.
    DIR *dir = lseek(fd, here->start, SEEK_SET) < 0 ? NULL : fdopendir(fd);
    if (!dir) { view.notice = problem(errno); close(fd); return; }
    next = here->start;
    for (int i = 0; i < SCAN_LIMIT; ++i) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
            if (errno) view.notice = problem(errno);
            view.more = false;
            break;
        }
        view.more = true;
        const char *name = entry->d_name;
        struct stat st;
        if (visible(name) && strlen(name) < NAME_SIZE &&
            !fstatat(fd, name, &st, AT_SYMLINK_NOFOLLOW) &&
            (S_ISDIR(st.st_mode) || (S_ISREG(st.st_mode) && (!view.games || cartridge(name)))) &&
            !hidden_attribute(fd, name)) {
            if (view.count == FILE_ROWS) break;
            struct file_row *row = &view.rows[view.count++];
            strcpy(row->name, name);
            row->folder = S_ISDIR(st.st_mode);
            row->size = st.st_size;
        }
        next = entry->d_off;
    }
    closedir(dir);
    if (view.count)
        view.selected = here->selected < view.count ? here->selected : view.count - 1;
}

static void page(bool forward)
{
    struct location *here = &path[depth];
    if (forward && view.more) {
        here->back[here->page % HISTORY] = here->start;
        here->page++;
        here->start = next;
    } else if (!forward && here->page) {
        unsigned index = --here->page % HISTORY;
        here->start = here->back[index];
        here->back[index] = 0;
        if (!here->start) here->page = 0;
    } else return;
    here->selected = forward ? 0 : FILE_ROWS - 1;
    load_page();
}

static void begin_name(enum file_mode mode)
{
    path[depth].selected = view.selected;
    view.mode = mode;
    view.keys = keys[0];
    view.x = view.y = 0;
    strcpy(view.input, mode == RENAME_FILE ? view.rows[view.selected].name : "");
    view.length = view.cursor = strlen(view.input);
}

static void edit(const char *name)
{
    int error = text_open(path[depth].fd, name, view.input, &view.length);
    if (error) { view.notice = problem(error); return; }
    strcpy(view.document, name);
    view.keys = keys[0];
    view.x = view.y = view.cursor = 0;
    view.dirty = view.discard = view.moving = false;
    view.mode = EDIT;
    path[depth].selected = view.selected;
}

static void apply_name(void)
{
    int fd = path[depth].fd;
    char *name = view.input;
    if (!valid(name)) { view.notice = "INVALID NAME"; return; }
    int result;
    if (view.mode == NEW_FOLDER) {
        result = mkdirat(fd, name, 0775);
    } else if (view.mode == NEW_FILE) {
        result = openat(fd, name, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0664);
        if (result >= 0) result = close(result);
    } else {
        const char *old = view.rows[view.selected].name;
        // The V90's VFAT supports RENAME_NOREPLACE. Never fall back to
        // a check followed by a potentially destructive rename.
        result = syscall(SYS_renameat2, fd, old, fd, name, RENAME_NOREPLACE);
    }
    if (result < 0) { view.notice = problem(errno); return; }
    bool open_new = view.mode == NEW_FILE && text_name(name);
    char created[NAME_SIZE];
    if (open_new) strcpy(created, name);
    view.notice = fsync(fd) ? "CHANGED BUT SYNC FAILED" : "DONE";
    load_page();
    if (open_new) edit(created);
}

static void type_key(int key)
{
    bool editing = view.mode == EDIT;
    if (editing && view.discard) {
        if (key == KEY_LEFTALT) load_page();
        if (key == KEY_LEFTCTRL) view.discard = false;
        return;
    }
    if (editing && key == KEY_ESC) { view.moving = !view.moving; return; }
    if (editing && view.moving) {
        if (key == KEY_UP || key == KEY_DOWN) {
            view.cursor = text_vertical(view.input, view.cursor, key == KEY_DOWN);
            return;
        }
        if (key == KEY_LEFT) key = KEY_PAGEUP;
        if (key == KEY_RIGHT) key = KEY_PAGEDOWN;
    }
    if (key == KEY_LEFT) view.x = (view.x + KEY_COLS - 1) % KEY_COLS;
    else if (key == KEY_RIGHT) view.x = (view.x + 1) % KEY_COLS;
    else if (key == KEY_UP) view.y = (view.y + KEY_ROWS - 1) % KEY_ROWS;
    else if (key == KEY_DOWN) view.y = (view.y + 1) % KEY_ROWS;
    else if (key == KEY_TAB) view.keys = view.keys == keys[0] ? keys[1] : keys[0];
    else if (key == KEY_PAGEUP && view.cursor) --view.cursor;
    else if (key == KEY_PAGEDOWN && view.cursor < view.length) ++view.cursor;
    else if (key == KEY_LEFTCTRL) {
        if (editing && view.dirty) view.discard = true;
        else view.mode = BROWSE;
    } else if (key == KEY_ENTER) {
        if (!editing) { apply_name(); return; }
        if (!view.dirty) { load_page(); return; }
        int fd = path[depth].fd;
        int error = text_save(fd, view.input, view.length);
        if (error) { view.notice = problem(error); return; }
        view.notice = fsync(fd) ? "CHANGED BUT SYNC FAILED" : "SAVED";
        load_page();
    }
    else if (key == KEY_BACKSPACE && view.cursor) {
        memmove(view.input + view.cursor - 1, view.input + view.cursor, view.length - view.cursor + 1);
        --view.cursor;
        view.input[--view.length] = 0;
        view.dirty = true;
    } else if (key == KEY_LEFTALT || key == KEY_SPACE || (editing && key == KEY_LEFTSHIFT)) {
        if (view.length >= (editing ? TEXT_LIMIT : NAME_SIZE - 1)) {
            view.notice = editing ? "TEXT LIMIT IS 16 KIB" : "NAME TOO LONG";
            return;
        }
        view.dirty = true;
        memmove(view.input + view.cursor + 1, view.input + view.cursor, view.length - view.cursor + 1);
        view.input[view.cursor++] = key == KEY_LEFTSHIFT ? '\n' : key == KEY_SPACE ? ' ' : view.keys[view.y][view.x];
        ++view.length;
    }
}

static bool press(int key)
{
    view.notice = NULL;
    if (view.systems) {
        if (key == KEY_LEFTCTRL) return false;
        if (key == KEY_UP && current) --current;
        if (key == KEY_DOWN && current + 1 < total) ++current;
        if (key == KEY_LEFT && view.previous) current -= FILE_ROWS;
        if (key == KEY_RIGHT && view.more) {
            current += FILE_ROWS;
            if (current >= total) current = total - 1;
        }
        if (key == KEY_LEFTALT) {
            if (!strcmp(systems[current].formats, "-")) {
                printf("%s/@\n", systems[current].key);
                return false;
            }
            view.systems = false;
            path[0].page = path[0].start = path[0].selected = 0;
            load_page();
        } else system_page();
        return true;
    }
    if (view.games && (key == KEY_LEFTSHIFT || key == KEY_SPACE || key == KEY_ESC))
        return true;
    if (view.mode != BROWSE) { type_key(key); return true; }
    struct location *here = &path[depth];
    if (key == KEY_LEFTCTRL) {
        if (!depth) {
            if (!total) return false;
            system_page();
            return true;
        }
        close(here->fd);
        --depth;
        load_page();
    } else if (key == KEY_LEFTSHIFT) begin_name(NEW_FILE);
    else if (key == KEY_SPACE) begin_name(NEW_FOLDER);
    else if (key == KEY_LEFT || key == KEY_RIGHT) page(key == KEY_RIGHT);
    else if (key == KEY_UP) {
        if (view.selected) --view.selected;
        else page(false);
    } else if (key == KEY_DOWN) {
        if (view.selected + 1 < view.count) ++view.selected;
        else page(true);
    } else if (view.count && key == KEY_ESC) begin_name(RENAME_FILE);
    else if (view.count && key == KEY_LEFTALT) {
        struct file_row *row = &view.rows[view.selected];
        if (view.games && !row->folder) {
            // stdout carries one relative path to the USB lock holder.
            if (total) printf("%s/", systems[current].key);
            for (unsigned i = 1; i <= depth; ++i) printf("%s/", path[i].name);
            puts(row->name);
            return false;
        }
        if (!row->folder) edit(row->name);
        else if (depth + 1 >= MAX_DEPTH) view.notice = "FOLDER DEPTH LIMIT";
        else {
            int fd = openat(here->fd, row->name, DIRECTORY);
            if (fd < 0) view.notice = problem(errno);
            else {
                here->selected = view.selected;
                struct location *child = &path[++depth];
                *child = (struct location){.fd = fd};
                strcpy(child->name, row->name);
                load_page();
            }
        }
    }
    return true;
}

int main(int argc, char **argv)
{
    view.games = argc == 2 && !strcmp(argv[1], "--games");
    if (argc != 1 && !view.games) return 1;
    screen_set_theme(theme_load());
    int keypad = keypad_open();
    if (keypad < 0 || !screen_open()) return 1;
    if (setgroups(0, NULL) || setgid(1001) || setuid(1004) ||
        prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0)) {
        perror("Explorer privileges");
        return 1;
    }
    path[0].fd = open(view.games ? "/run/flip-data/ROMs" : "/run/flip-data", DIRECTORY);
    if (path[0].fd < 0) { perror("DATA"); return 1; }
    strcpy(path[0].name, view.games ? "DATA/ROMs" : "DATA");
    if (view.games && !read_systems()) { fprintf(stderr, "Invalid system catalog\n"); return 1; }
    if (total) system_page();
    else load_page();
    screen_files(&view);
    bool dropped = false;
    struct flip_event ev;
    while (read(keypad, &ev, sizeof ev) == sizeof ev) {
        if (ev.type == EV_SYN && ev.code == SYN_DROPPED) dropped = true;
        if (ev.type == EV_SYN && ev.code == SYN_REPORT) dropped = false;
        if (dropped || ev.type != EV_KEY) continue;
        bool repeat = ev.code == KEY_UP || ev.code == KEY_DOWN || ev.code == KEY_LEFT ||
                      ev.code == KEY_RIGHT || ev.code == KEY_BACKSPACE;
        if (ev.value != 1 && !(ev.value == 2 && repeat)) continue;
        if (!press(ev.code)) break;
        screen_files(&view);
    }
    screen_close();
    return 0;
}
