#ifndef FLIP_SCREEN_H
#define FLIP_SCREEN_H
#include <stdbool.h>
#include <stddef.h>
bool screen_open(void);
bool screen_menu(unsigned selected, bool confirming, bool proceed, int mv);
bool screen_usb(unsigned selected, const char *status);
bool screen_launcher(unsigned selected, bool opened, int percent, int charge, bool charging);
int screen_light(bool maximum);
bool screen_set_light(int level);
void screen_app(const char *name, size_t index, size_t count,
                int charge, bool charging, const char *info);
enum { WELCOME_PAGES = 4 };
bool screen_welcome(unsigned page);
bool screen_setup(bool formatting);
bool screen_status(const char *title, const char *line);
void screen_close(void);
int screen_preview(const char *state, const char *path);
#endif
