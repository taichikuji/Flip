/* Host/ARM smoke checks. Exercise real names and files, never system paths. */
#include "apps.h"
#include "battery.h"
#undef NDEBUG // Zig defines this for size-optimized builds; keep test checks.
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    assert(argc == 2);
    int dir = open(argv[1], O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    assert(dir >= 0);
    char names[APP_LIMIT][APP_NAME];
    assert(apps_scan(dir, names) == 2);
    assert(!strcmp(names[0], "A-first.sh") && !strcmp(names[1], "z-last.sh"));
    assert(app_run(dir, "../A-first.sh") != 0);
    assert(app_run(dir, "link.sh") != 0);
    assert(app_run(dir, "folder.sh") != 0);
    // On a non-root test host the privilege transition must fail closed.
    if (getuid() != 0)
        assert(app_run(dir, "A-first.sh") != 0);
    close(dir);
    const int thresholds[] = {3520, 3700, 3800, 3900, 4100};
    for (unsigned i = 0; i < sizeof(thresholds) / sizeof(*thresholds); ++i) {
        assert(battery_bars(thresholds[i]) == (int)i);
        assert(battery_bars(thresholds[i] + 1) == (int)i + 1);
    }
    assert(battery_bars(2499) == -1 && battery_bars(4321) == -1);
    assert(battery_bars(3960) == 4 && battery_bars(4140) == 5 && battery_bars(4320) == 5);
    struct battery_filter filter = {0};
    assert(battery_smooth(&filter, 3960) == 4);
    assert(battery_smooth(&filter, 4140) == 4); // isolated higher reading
    assert(battery_smooth(&filter, 3960) == 4);
    assert(battery_smooth(&filter, 4140) == 5); // sustained higher readings
    assert(battery_smooth(&filter, 3870) == 4);
    assert(battery_smooth(&filter, -1) == -1);
    assert(battery_smooth(&filter, 3500) == 0);
    puts("PASS: shortcut scan rejects links, directories and unsafe names; battery bounds");
}
