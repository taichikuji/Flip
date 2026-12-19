#ifndef FLIP_GAMES_H
#define FLIP_GAMES_H

#include <stdbool.h>

#ifndef FLIP_RUN
#define FLIP_RUN "/run"
#endif
#ifndef FLIP_LIBRETRO
#define FLIP_LIBRETRO "/usr/share/libretro"
#endif
#ifndef FLIP_BIN
#define FLIP_BIN "/bin"
#endif

struct games;
struct games *games_open(void);
void games_autostart(struct games *g);
void games_close(struct games *g);
void games_release_cache(struct games *g);
bool games_update(struct games *g);
bool games_scan_pending(const struct games *g);
void games_show(struct games *g);
bool games_key(struct games *g, int key);
void games_battery(struct games *g, int charge, bool charging);
unsigned games_home_count(struct games *g);
const char *games_home_title(struct games *g, unsigned index);
void games_home_show(struct games *g, unsigned index, int charge, bool charging, bool refused);
bool games_home_options(struct games *g, unsigned index);
bool games_home_enter(struct games *g, unsigned index);
unsigned games_home_focus(struct games *g);
void games_resume(struct games *g, const char *path, const char *status);

#endif
