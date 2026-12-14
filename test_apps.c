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
    assert(battery_percent(-1) == -1 && battery_percent(6000) == -1);
    assert(battery_percent(3950) == 75 && battery_percent(4150) == 100);
    assert(battery_percent(4000) == 83 && battery_percent(4049) == 90);
    struct battery_filter filter = {0};
    assert(battery_smooth(&filter, 3950) == 75);
    assert(battery_smooth(&filter, 4050) == 75);
    assert(battery_smooth(&filter, 3950) == 75);
    assert(battery_smooth(&filter, 4050) == 80);
    assert(battery_smooth(&filter, 4050) == 85);
    assert(battery_smooth(&filter, 4050) == 90);
    assert(battery_smooth(&filter, -1) == -1);
    assert(battery_smooth(&filter, 3750) == 30);
    puts("PASS: shortcut scan rejects links, directories and unsafe names; battery bounds");
}
