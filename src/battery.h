#ifndef FLIP_BATTERY_H
#define FLIP_BATTERY_H
#include <stdbool.h>

// Coarse display bands from MiyooCFW; invalid input returns -1.
enum { BATTERY_BARS = 5 };
int battery_bars(int mv);
struct battery_filter {
    int samples[3];
    unsigned next;
    bool valid;
};
int battery_smooth(struct battery_filter *filter, int mv);
int battery_mv(void);
bool battery_charging(void);
#endif
