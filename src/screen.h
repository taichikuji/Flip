#ifndef FLIP_SCREEN_H
#define FLIP_SCREEN_H
#include <stdbool.h>
#include <stddef.h>
enum { HOME_SETTINGS, HOME_APPS, HOME_GAMES, HOME_TILE_COUNT };
enum { SETTING_THEME, SETTING_DISPLAY, SETTING_SOUND, SETTING_USB, SETTING_RESTART, SETTING_SHUTDOWN, SETTING_COUNT };
bool screen_open(void);
void screen_set_theme(unsigned index);
bool screen_theme(unsigned selected, unsigned saved, bool save_failed);
bool screen_menu(unsigned selected, bool confirming, bool proceed);
bool screen_usb(unsigned selected, const char *status);
bool screen_display(int percent);
bool screen_sound(int level, const char *status);
bool screen_launcher(unsigned selected, bool opened, int charge, bool charging);
int screen_light(bool maximum);
bool screen_set_light(int level);
void screen_app(const char *name, size_t index, size_t count,
                int charge, bool charging, const char *info);
enum { WELCOME_PAGES = 4 };
bool screen_welcome(unsigned page);
enum setup_stage { SETUP_PREPARE, SETUP_FORMAT, SETUP_FORMAT_BEFORE, SETUP_RESTART };
bool screen_setup(enum setup_stage stage);
bool screen_status(const char *title, const char *line);
enum { MUSIC_LIBRARY_ROWS = 5 };
bool screen_music_library(const char *const titles[MUSIC_LIBRARY_ROWS], unsigned first, unsigned selected,
                          unsigned total, const char *notice);
bool screen_music_now(const char *title, const char *artist, unsigned index,
                      unsigned total, unsigned elapsed, unsigned length, bool paused,
                      bool shuffle);
bool screen_music_options(unsigned selected, bool shuffle);
bool screen_music_mapping(const char *const labels[8], unsigned selected, bool save_failed);
void screen_close(void);
int screen_preview(const char *state, const char *path);
#endif
