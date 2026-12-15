#ifndef FLIP_APPS_H
#define FLIP_APPS_H
#include <stddef.h>

enum { APP_LIMIT = 32, APP_NAME = 24 };
#define APP_DIR "/run/flip-data/Apps"
size_t apps_scan(int folder, char names[APP_LIMIT][APP_NAME]);
int app_run(int folder, const char *name);
#endif
