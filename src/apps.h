#ifndef FLIP_APPS_H
#define FLIP_APPS_H
#include <stddef.h>
#include <stdbool.h>

enum { APP_LIMIT = 32, APP_FILENAME = 256, APP_TITLE = 32, APP_DESCRIPTION = 46, APP_DETAIL = 384, APP_ROWS = 5, APP_UNREADABLE = -256 };
enum app_icon { APP_TERMINAL, APP_MUSIC, APP_TOOL };
struct app_entry {
    char filename[APP_FILENAME];
    char title[APP_TITLE];
    char description[APP_DESCRIPTION];
    enum app_icon icon;
    bool bundle, favorite, ipk;
};

// A slash cannot occur in an SD entry. Reserve these identities for built-ins.
#define EXPLORER_ID "/explorer"
#define TERMINAL_ID "/terminal"
#define APP_DIR "/run/flip-data/Apps"
size_t apps_scan(int folder, struct app_entry entries[APP_LIMIT]);
void apps_load(int folder, struct app_entry *apps, size_t count, char last[APP_FILENAME]);
bool apps_save(int folder, const struct app_entry *apps, size_t count, const char *last);
size_t apps_focus(struct app_entry *apps, size_t count, const char *last);
void app_manual(int folder, const struct app_entry *app, char out[APP_DETAIL]);
int app_wait(int pid, int reader, char out[APP_DETAIL]);
int app_run(int folder, const struct app_entry *app, char out[APP_DETAIL]);
#endif
