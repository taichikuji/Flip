#ifndef FLIP_SCREEN_H
#define FLIP_SCREEN_H
#include <stdbool.h>
bool screen_open(void);
bool screen_menu(unsigned selected, bool confirming, bool proceed, int mv);
bool screen_usb(unsigned selected, const char *status);
bool screen_audio(int volume, const char *status);
bool screen_status(const char *title, const char *line);
void screen_close(void);
int screen_preview(const char *state, const char *path);
#endif
