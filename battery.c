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

int battery_percent(int mv)
{
    // Provisional single-cell curve. The ADC varies with load and USB power;
    // never use this display estimate as a shutdown trigger.
    static const struct { int mv, percent; } steps[] = {
        {4150,100}, {4050,90}, {3950,75}, {3850,55},
        {3750,30}, {3650,15}, {3500,5}, {2500,0},
    };
    if (mv < 2500 || mv > 5000)
        return -1;
    if (mv >= steps[0].mv)
        return steps[0].percent;
    for (unsigned i = 1; i < sizeof(steps) / sizeof(*steps); ++i) {
        if (mv >= steps[i].mv) {
            int span = steps[i - 1].mv - steps[i].mv;
            int rise = steps[i - 1].percent - steps[i].percent;
            return steps[i].percent + ((mv - steps[i].mv) * rise + span / 2) / span;
        }
    }
    return -1;
}

int battery_smooth(struct battery_filter *filter, int mv)
{
    int estimate = battery_percent(mv);
    if (estimate < 0) {
        filter->valid = false;
        return -1;
    }
    if (!filter->valid) {
        filter->samples[0] = filter->samples[1] = filter->samples[2] = estimate;
        filter->next = 0;
        filter->last = estimate;
        filter->valid = true;
        return estimate;
    }

    // Reject a lone spike and move by at most five points per 10-second poll.
    filter->samples[filter->next] = estimate;
    filter->next = (filter->next + 1) % 3;
    int a = filter->samples[0], b = filter->samples[1], c = filter->samples[2];
    int low = a < b ? a : b, high = a > b ? a : b;
    int middle = c < low ? low : c > high ? high : c;
    int delta = middle - filter->last;
    filter->last += delta > 5 ? 5 : delta < -5 ? -5 : delta;
    return filter->last;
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
