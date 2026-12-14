#ifndef FLIP_BATTERY_H
#define FLIP_BATTERY_H
#include <stdbool.h>

// Percent is a coarse estimate, not a fuel gauge; invalid input returns -1.
int battery_percent(int mv);
int battery_mv(void);
bool battery_charging(void);
#endif
