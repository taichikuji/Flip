/* Host/ARM smoke checks. Exercise real names and files, never system paths. */
#include "apps.h"
#include "battery.h"
#undef NDEBUG // Zig defines this for size-optimized builds; keep test checks.
#include <assert.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    assert(argc == 2);
    int dir = open(argv[1], O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    assert(dir >= 0);
    struct app_entry apps[APP_LIMIT];
    assert(apps_scan(dir, apps) == 5);
    assert(!strcmp(apps[0].filename, "Z tool.SH") && !strcmp(apps[0].title, "A first"));
    assert(!strcmp(apps[0].description, "Look at the system") && apps[0].icon == APP_TOOL);
    assert(!strcmp(apps[1].filename, "B plain.sh") && !strcmp(apps[1].title, "B plain"));
    assert(!strcmp(apps[1].description, "Shell shortcut") && apps[1].icon == APP_TERMINAL);
    assert(!strcmp(apps[2].title, "Hello Flip") && apps[2].icon == APP_TERMINAL);
    assert(!strcmp(apps[3].title, "Hello Folder") && apps[3].bundle);
    assert(!strcmp(apps[4].title, "Z embedded"));
    char out[APP_DETAIL], last[APP_FILENAME];
    app_manual(dir, &apps[3], out);
    assert(strstr(out, "reads message.txt"));
    app_manual(dir, &apps[1], out); // Sidecar symlinks are ignored.
    assert(!strcmp(out, "Shell shortcut"));

    apps[3].favorite = true;
    assert(apps_save(dir, apps, 5, "Z tool.SH"));
    assert(apps_scan(dir, apps) == 5);
    apps_load(dir, apps, 5, last);
    assert(!strcmp(last, "Z tool.SH"));
    assert(apps_focus(apps, 5, last) == 1 && apps[0].favorite && apps[0].bundle);
    assert(apps_focus(apps, 5, "removed") == 0);

    // Check the production diagnostic reader against a real, noisy child.
    int io[2];
    assert(pipe2(io, O_CLOEXEC) == 0);
    assert(fcntl(io[0], F_SETFL, O_NONBLOCK) == 0);
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        close(io[0]);
        char chunk[1024];
        memset(chunk, 'x', sizeof chunk);
        for (int i = 0; i < 128; ++i)
            assert(write(io[1], chunk, sizeof chunk) == sizeof chunk);
        const char tail[] = "\n\aUseful diagnostic\n";
        assert(write(io[1], tail, sizeof tail - 1) == sizeof tail - 1);
        _exit(7);
    }
    close(io[1]);
    assert(app_wait(pid, io[0], out) == 7 && strstr(out, "Useful diagnostic"));
    assert(strlen(out) < APP_DETAIL && !strchr(out, '\a'));
    assert(pipe2(io, O_CLOEXEC) == 0);
    pid = fork();
    assert(pid >= 0);
    if (!pid) {
        close(io[0]);
        dprintf(io[1], "Error loading shared library libSDL.so: No such file\n");
        for (int i = 0; i < 50; i++)
            dprintf(io[1], "Error relocating demo: symbol not found\n");
        _exit(127);
    }
    close(io[1]);
    assert(app_wait(pid, io[0], out) == 127 && strstr(out, "libSDL.so"));
    pid = fork();
    assert(pid >= 0);
    if (!pid) {
        raise(SIGTERM);
        _exit(1);
    }
    assert(app_wait(pid, -1, out) == -SIGTERM - 1);
    const struct app_entry bad[] = {
        {.filename = "../B plain.sh"}, {.filename = "link.sh"}, {.filename = "folder.sh"},
        {.filename = "pipe.sh"}, {.filename = ".hidden.sh"}, {.filename = "linked-folder", .bundle = true},
        {.filename = "linked-launch", .bundle = true}, {.filename = "pipe-entry", .bundle = true},
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        assert(app_run(dir, &bad[i], out) == APP_UNREADABLE);
    if (getuid() != 0)
        assert(app_run(dir, &apps[0], out) == 126); // No privilege transition means no app execution.
    else
        assert(app_run(dir, &apps[0], out) == 0 && !strcmp(out, "Hello from an app folder!"));
    puts("PASS: bundles, safe help, saved favorites, diagnostics and rejected app paths");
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
    puts("PASS: headers and names are accepted; links, FIFOs and hidden files are rejected; battery bounds");
}
