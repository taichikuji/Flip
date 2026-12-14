#include "battery.h"

#include <stdio.h>
#include <string.h>

#define BATTERY "/sys/class/power_supply/miyoo-battery/"

int battery_mv(void)
{
    FILE *f = fopen(BATTERY "voltage_now", "r");
    if (!f)
        return -1;
    int mv = -1;
    char extra;
    // The pinned driver reports millivolts, not the normal sysfs microvolts.
    if (fscanf(f, "%d %c", &mv, &extra) != 1 || mv < 2500 || mv > 5000)
        mv = -1;
    fclose(f);
    return mv;
}

int battery_bars(int mv)
{
    // Match MiyooCFW gmenu2x/src/platform/miyoo.h's strict thresholds
    // without treating an invalid voltage as a charging indicator.
    static const int thresholds[BATTERY_BARS] = {3520, 3700, 3800, 3900, 4100};
    if (mv < 2500 || mv > 4320)
        return -1;
    int bars = 0;
    while (bars < BATTERY_BARS && mv > thresholds[bars])
        ++bars;
    return bars;
}

int battery_smooth(struct battery_filter *filter, int mv)
{
    int estimate = battery_bars(mv);
    if (estimate < 0) {
        filter->valid = false;
        return -1;
    }
    if (!filter->valid) {
        filter->samples[0] = filter->samples[1] = filter->samples[2] = estimate;
        filter->next = 0;
        filter->valid = true;
        return estimate;
    }

    // The median ignores a single spike without inventing a percentage.
    filter->samples[filter->next] = estimate;
    filter->next = (filter->next + 1) % 3;
    int a = filter->samples[0], b = filter->samples[1], c = filter->samples[2];
    int low = a < b ? a : b, high = a > b ? a : b;
    return c < low ? low : c > high ? high : c;
}

bool battery_charging(void)
{
    FILE *f = fopen(BATTERY "status", "r");
    if (!f)
        return false;
    char status[24];
    // Unknown on the original V90 is not a license to infer from voltage.
    bool charging = fgets(status, sizeof(status), f) &&
                    !strcmp(status, "Charging\n");
    fclose(f);
    return charging;
}
