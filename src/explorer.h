#ifndef FLIP_EXPLORER_H
#define FLIP_EXPLORER_H

#include "editor.h"
#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

enum { FILE_ROWS = 6, NAME_SIZE = 256, KEY_ROWS = 4, KEY_COLS = 12 };
enum file_mode { BROWSE, NEW_FILE, NEW_FOLDER, RENAME_FILE, EDIT };
struct file_row {
    char name[NAME_SIZE];
    off_t size;
    bool folder;
};

struct file_view {
    enum file_mode mode;
    struct file_row rows[FILE_ROWS];
    unsigned count, selected;
    const char *folder, *notice, *help;
    bool more, previous, games, systems, home, options;
    int charge;
    bool charging;
    const char (*keys)[KEY_COLS + 1];
    unsigned x, y;
    bool dirty, discard, moving;
    char document[NAME_SIZE], input[TEXT_LIMIT + 1];
    size_t cursor, length;
};
void screen_files(const struct file_view *view);
#endif
