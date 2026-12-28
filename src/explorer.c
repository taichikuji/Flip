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
    unsigned char rows[HISTORY];
    unsigned page, offset, selected;
};
static struct location path[MAX_DEPTH];
static unsigned depth;
// Page boundary and end of the visible window can differ while scrolling.
static off_t next, window_end;
static unsigned scanned, page_entries;
static struct file_view view;
static char input[TEXT_LIMIT + 1];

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

static void read_window(bool advance)
{
    struct location *here = &path[depth];
    view.mode = BROWSE;
    view.folder = here->name;
    view.previous = here->page || here->offset;
    view.more = false;
    view.count = view.selected = 0;
    int fd = openat(here->fd, ".", DIRECTORY);
    if (fd < 0) { view.notice = problem(errno); return; }
    // d_off is an opaque 64-bit cookie. Reopen before seeking to avoid
    // sharing libc's directory buffer or truncating it to an ARM long.
    // A scan capped before lookahead may have no next visible entry.
    if (scanned == SCAN_LIMIT) advance = false;
    off_t start = advance ? window_end : here->start;
    DIR *dir = lseek(fd, start, SEEK_SET) < 0 ? NULL : fdopendir(fd);
    if (!dir) { view.notice = problem(errno); close(fd); return; }
    // Down at the bottom retains five rows. Avoid repeating FAT attribute
    // queries for those files and for the prefix above the viewport.
    if (advance) {
        view.count = FILE_ROWS - 1;
        memmove(view.rows, view.rows + 1, view.count * sizeof view.rows[0]);
    }
    unsigned seen = advance ? here->offset + view.count : 0;
    if (!advance) {
        next = start;
        scanned = page_entries = 0;
    } else if (!here->offset) {
        // The retained rows now belong to the next page.
        scanned -= page_entries;
    }
    window_end = start;
    while (scanned < SCAN_LIMIT) {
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
            (S_ISDIR(st.st_mode) || S_ISREG(st.st_mode)) &&
            !hidden_attribute(fd, name)) {
            if (view.count == FILE_ROWS) break;
            if (seen++ >= here->offset) {
                struct file_row *row = &view.rows[view.count++];
                strcpy(row->name, name);
                row->folder = S_ISDIR(st.st_mode);
                row->size = st.st_size;
            }
        }
        window_end = entry->d_off;
        ++scanned;
        if (seen <= FILE_ROWS) {
            next = window_end;
            page_entries = scanned;
        }
    }
    closedir(dir);
    if (view.count)
        view.selected = here->selected < view.count ? here->selected : view.count - 1;
}

static void load_page(void)
{
    read_window(false);
}

static void move_window(bool forward, bool single)
{
    struct location *here = &path[depth];
    if (forward) {
        if (!view.more) return;
        unsigned span = here->offset + view.count;
        if (single && view.count == FILE_ROWS && here->offset + 1 < FILE_ROWS) {
            ++here->offset;
            here->selected = FILE_ROWS - 1;
        } else {
            // The scan limit can end a page early among hidden entries.
            unsigned slot = here->page++ % HISTORY;
            here->back[slot] = here->start;
            here->rows[slot] = span < FILE_ROWS ? span : FILE_ROWS;
            here->start = next;
            here->selected = span - here->rows[slot];
            here->offset = 0;
        }
    } else if (here->offset && (single || !here->page)) {
        here->offset = single ? here->offset - 1 : 0;
        here->selected = 0;
    } else if (here->page) {
        unsigned slot = --here->page % HISTORY;
        here->start = here->back[slot];
        here->back[slot] = 0;
        if (!here->start && here->page) here->page = 0; // History exhausted.
        unsigned rows = here->rows[slot];
        here->rows[slot] = 0;
        here->offset = single && rows ? rows - 1 : 0;
        here->selected = single ? 0 : FILE_ROWS - 1;
    } else return;
    read_window(forward && single && view.count == FILE_ROWS);
}

static void begin_name(enum file_mode mode)
{
    path[depth].selected = view.selected;
    view.mode = mode;
    view.keys = keys[0];
    view.x = view.y = 0;
    view.input = input;
    strcpy(view.input, mode == RENAME_FILE ? view.rows[view.selected].name : "");
    view.length = view.cursor = strlen(view.input);
}

static void edit(const char *name)
{
    int error = text_open(path[depth].fd, name, input, &view.length);
    if (error) { view.notice = problem(error); return; }
    view.input = input;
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
    if (view.mode != BROWSE) { type_key(key); return true; }
    struct location *here = &path[depth];
    if (key == KEY_LEFTCTRL) {
        if (!depth) return false;
        close(here->fd);
        --depth;
        load_page();
    } else if (key == KEY_LEFTSHIFT) begin_name(NEW_FILE);
    else if (key == KEY_SPACE) begin_name(NEW_FOLDER);
    else if (key == KEY_LEFT || key == KEY_RIGHT) move_window(key == KEY_RIGHT, false);
    else if (key == KEY_UP) {
        if (view.selected) --view.selected;
        else move_window(false, true);
    } else if (key == KEY_DOWN) {
        if (view.selected + 1 < view.count) ++view.selected;
        else move_window(true, true);
    } else if (view.count && key == KEY_ESC) begin_name(RENAME_FILE);
    else if (view.count && key == KEY_LEFTALT) {
        struct file_row *row = &view.rows[view.selected];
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
    (void)argv;
    if (argc != 1) return 1;
    screen_set_theme(theme_load());
    int keypad = keypad_open();
    if (keypad < 0 || !screen_open()) return 1;
    if (setgroups(0, NULL) || setgid(1001) || setuid(1004) ||
        prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0)) {
        perror("Explorer privileges");
        return 1;
    }
    path[0].fd = open("/run/flip-data", DIRECTORY);
    if (path[0].fd < 0) { perror("DATA"); return 1; }
    strcpy(path[0].name, "DATA");
    load_page();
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
