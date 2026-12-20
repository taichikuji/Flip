#ifndef FLIP_SCREEN_H
#define FLIP_SCREEN_H
#include <stdbool.h>
#include <stddef.h>
// Move only when the cursor crosses an edge. A rescan can shorten the list.
static inline unsigned list_first(unsigned first, unsigned selected, unsigned count, unsigned rows)
{
    if (count <= rows) return 0;
    if (first > count - rows) first = count - rows;
    if (selected < first) return selected;
    if (selected >= first + rows) return selected + 1 - rows;
    return first;
}

enum { SETTING_THEME, SETTING_DISPLAY, SETTING_SOUND, SETTING_USB, SETTING_HELP, SETTING_AUTOSTART, SETTING_RESTART, SETTING_SHUTDOWN, SETTING_COUNT };
bool screen_open(void);
bool screen_console(bool graphics);
void screen_set_theme(unsigned index);
bool screen_theme(unsigned selected, unsigned saved, bool save_failed);
bool screen_menu(unsigned selected, bool confirming, bool proceed, bool autostart);
bool screen_usb(unsigned selected, const char *status);
bool screen_display(int percent);
bool screen_sound(int level, const char *status);
int screen_light(bool maximum);
bool screen_set_light(int level);
struct app_entry;
enum apps_view { APPS_LIST, APPS_ADD, APPS_ACTIONS, APPS_MANUAL, APPS_RESULT };
unsigned screen_app_scroll_max(enum apps_view view, const char *detail);
void screen_apps(const struct app_entry *apps, size_t count, size_t selected, enum apps_view view,
                 unsigned action, unsigned scroll, int charge, bool charging, const char *status, const char *detail);
bool screen_guide(unsigned page);
enum { WELCOME_PAGES = 4 };
bool screen_welcome(unsigned page, bool clean_install);
enum setup_stage { SETUP_PREPARE, SETUP_FORMAT, SETUP_FORMAT_BEFORE, SETUP_READY, SETUP_CONTINUE, SETUP_RETRY, SETUP_BUSY };
bool screen_setup(enum setup_stage stage);
bool screen_status(const char *title, const char *line);
enum { MUSIC_LIBRARY_ROWS = 5 };
bool screen_music_library(const char *const titles[MUSIC_LIBRARY_ROWS], unsigned first, unsigned selected,
                          unsigned total, const char *album, const char *notice);
bool screen_music_now(const char *title, const char *artist, unsigned index,
                      unsigned total, unsigned elapsed, unsigned length, bool paused,
                      bool shuffle);
bool screen_music_options(unsigned selected, bool shuffle);
bool screen_music_mapping(const char *const labels[8], unsigned selected, bool save_failed);
void screen_close(void);
int screen_preview(const char *state, const char *path);
#endif
