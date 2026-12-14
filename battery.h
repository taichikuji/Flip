#ifndef FLIP_BATTERY_H
#define FLIP_BATTERY_H
#include <stdbool.h>

// Percent is a coarse estimate, not a fuel gauge; invalid input returns -1.
int battery_percent(int mv);
struct battery_filter {
    int samples[3], last;
    unsigned next;
    bool valid;
};
int battery_smooth(struct battery_filter *filter, int mv);
int battery_mv(void);
bool battery_charging(void);
#endif
