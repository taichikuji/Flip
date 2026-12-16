/* Exercise the same key handler as the V90 with a private directory. */
#define main explorer_main
#include "../src/explorer.c"
#undef main
#undef NDEBUG
#include <assert.h>

static void type(const char *text)
{
    while (*text) {
        unsigned y;
        for (y = 0; y < KEY_ROWS; ++y) {
            const char *found = strchr(view.keys[y], *text);
            if (!found) continue;
            while (view.y != y) press(KEY_DOWN);
            while (view.x != (unsigned)(found - view.keys[y])) press(KEY_RIGHT);
            press(KEY_LEFTALT);
            break;
        }
        assert(y < KEY_ROWS);
        ++text;
    }
}

static void file(const char *name, const char *data)
{
    FILE *f = fopen(name, "w");
    assert(f && fputs(data, f) >= 0 && !fclose(f));
}

static void select_entry(const char *name)
{
    for (unsigned i = 0; i < view.count; ++i)
        if (!strcmp(view.rows[i].name, name)) {
            view.selected = i;
            return;
        }
    assert(0);
}

int main(int argc, char **argv)
{
    assert(argc == 2 && !chdir(argv[1]));
    path[0].fd = open(".", DIRECTORY);
    assert(path[0].fd >= 0);
    strcpy(path[0].name, "DATA");
    assert(!symlink("/", "link"));
    file(".hidden", "private");
    load_page();
    assert(!view.count && !view.more);
    press(KEY_SPACE);
    type("test");
    press(KEY_ENTER);
    assert(view.count == 1 && view.rows[0].folder);
    press(KEY_LEFTALT);
    assert(depth == 1);
    press(KEY_LEFTSHIFT);
    type("a.txt");
    press(KEY_ENTER);
    assert(view.count == 1 && !view.rows[0].size);
    press(KEY_ESC);
    for (int i = 0; i < 5; ++i) press(KEY_BACKSPACE);
    type("b.txt");
    press(KEY_ENTER);
    assert(!access("test/b.txt", F_OK) && access("test/a.txt", F_OK));
    file("test/existing", "keep");
    press(KEY_ESC);
    strcpy(view.input, "existing");
    press(KEY_ENTER);
    assert(view.mode == RENAME_FILE && strstr(view.notice, "EXISTS"));
    assert(!access("test/b.txt", F_OK));
    press(KEY_LEFTCTRL);
    press(KEY_LEFTSHIFT);
    type("existing");
    press(KEY_ENTER);
    assert(view.mode == NEW_FILE && strstr(view.notice, "EXISTS"));
    press(KEY_LEFTCTRL);
    assert(!valid("..") && !valid(".private") && !valid("x/y") && !valid("trailing."));
    assert(!valid("x\\y") && !valid("") && !valid("a*"));
    press(KEY_LEFTCTRL);
    assert(!depth);
    select_entry("test");
    press(KEY_ESC);
    type("2");
    press(KEY_ENTER);
    assert(!access("test2/existing", F_OK));
    assert(!chmod(".", 0555));
    press(KEY_SPACE);
    type("blocked");
    press(KEY_ENTER);
    assert(!chmod(".", 0755));
    assert(view.mode == NEW_FOLDER && strstr(view.notice, "DENIED"));
    press(KEY_LEFTCTRL);
    assert(!mkdir("large", 0755));
    for (unsigned i = 0; i < 2048; ++i) {
        char name[32];
        snprintf(name, sizeof name, "large/item%04u", i);
        file(name, "x");
    }
    load_page();
    select_entry("large");
    press(KEY_LEFTALT);
    char first[NAME_SIZE];
    strcpy(first, view.rows[0].name);
    press(KEY_RIGHT);
    assert(strcmp(first, view.rows[0].name));
    press(KEY_LEFT);
    assert(!strcmp(first, view.rows[0].name));
    unsigned seen = view.count;
    while (view.more && seen <= 2048) {
        press(KEY_RIGHT);
        seen += view.count;
    }
    assert(seen == 2048 && !view.more);
    press(KEY_LEFTCTRL);
    assert(!press(KEY_LEFTCTRL));
    puts("PASS: Explorer keys, collisions, permissions, hidden files, links and 2048 entries");
}
