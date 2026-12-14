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
    for (unsigned i = 0; i < sizeof(steps) / sizeof(*steps); ++i)
        if (mv >= steps[i].mv)
            return steps[i].percent;
    return -1;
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
