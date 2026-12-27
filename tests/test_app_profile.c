/* Test the same resolver used by Flip Launcher and the privileged helper. */
#define FLIP_FACTORY_APPS "./factory"
#define FLIP_USER_APPS "./config"
#include "../src/app-profile.c"
#include "apps.h"
#undef NDEBUG
#include <assert.h>

static void file(const char *n, const char *s)
{
    FILE *f = fopen(n, "w");
    assert(f && fputs(s, f) >= 0 && !fclose(f));
}

int main(int argc, char **argv)
{
    assert(argc == 2 && !chdir(argv[1]));
    assert(!mkdir("factory", 0755) && !mkdir("config", 0755) && !mkdir("config/SD", 0755));
    file("factory/terminal.conf", "title=Terminal\nmode=supervised\ntarget=/bin/st-sdl\n");
    file("factory/explorer.conf", "mode=system\ntarget=/etc/flip-explorer\n");
    struct app_profile p;
    assert(app_profile_builtin("terminal", &p) && p.supervised && !strcmp(p.target, "/bin/st-sdl"));
    assert(p.cwd == APP_CWD_BASE && !p.nargs);
    file("config/terminal.conf", "title=My shell\r\ncwd=data\r\narg=one argument\r\narg=two\r\n");
    assert(app_profile_builtin("terminal", &p) && !strcmp(p.title, "My shell"));
    assert(p.cwd == APP_CWD_DATA && p.nargs == 2 && !strcmp(p.arg[0], "one argument"));
    assert(!strcmp(app_profile_cwd(&p), "/run/flip-data"));
    file("config/terminal.conf", "title=Unsafe\ntarget=/bin/sh\nroot=true\n");
    assert(app_profile_builtin("terminal", &p) && !strcmp(p.title, "Terminal"));
    assert(p.supervised && !strcmp(p.target, "/bin/st-sdl") && !p.nargs);
    assert(!unlink("config/terminal.conf"));
    assert(app_profile_builtin("terminal", &p) && p.cwd == APP_CWD_BASE);
    assert(!app_profile_builtin("../terminal", &p));
    file("config/SD/New game.sh.conf", "title=My Game\ncwd=apps\narg=$(no shell)\n");
    app_profile_sd("New game.sh", true, &p);
    assert(!strcmp(p.title, "My Game") && !p.target[0] && !p.supervised);
    assert(p.cwd == APP_CWD_APPS && p.nargs == 1 && !strcmp(p.arg[0], "$(no shell)"));
    file("config/explorer.conf", "title=Changed\narg=/root\n");
    assert(app_profile_builtin("explorer", &p) && !p.title[0] && !p.nargs && !p.supervised);
    assert(!symlink("../terminal.conf", "config/SD/terminal.conf"));
    app_profile_sd("terminal", true, &p);
    assert(!p.title[0] && !p.target[0]);
    // Existing scripts and folders need no rewrite when adding or resetting profiles.
    assert(!mkdir("Apps", 0755) && !mkdir("Apps/My Reader", 0755));
    file("Apps/New game.sh", "# flip-title: Original\necho \"$#:$1\"\n");
    file("Apps/My Reader/launch.sh", "# flip-title: Reader\n# flip-icon: tool\necho \"$#:$1:${PWD##*/}\"\n");
    file("config/SD/New game.sh.conf", "title=My Game\narg=$(no shell)\n");
    int dir = open("Apps", O_RDONLY | O_DIRECTORY);
    struct app_entry apps[APP_LIMIT];
    assert(apps_scan(dir, apps) == 2 && !strcmp(apps[0].title, "My Game"));
    assert(!strcmp(apps[0].filename, "New game.sh") && !apps[0].bundle);
    assert(apps[1].bundle && !strcmp(apps[1].title, "Reader"));
    file("config/SD/My Reader.conf", "title=Books\ndescription=Library\narg=two words\n");
    assert(apps_scan(dir, apps) == 2 && apps[0].bundle && apps[0].icon == APP_TOOL);
    assert(!strcmp(apps[0].filename, "My Reader") && !strcmp(apps[0].description, "Library"));
    app_profile_sd(apps[0].filename, true, &p);
    assert(p.cwd == APP_CWD_BASE && p.nargs == 1 && !strcmp(p.arg[0], "two words"));
    if (!geteuid()) { // Run the real privilege drop and shell in the ARM system VM.
        char output[APP_DETAIL];
        assert(!app_run(dir, &apps[0], output) && !strcmp(output, "1:two words:My Reader"));
        assert(!app_run(dir, &apps[1], output) && !strcmp(output, "1:$(no shell)"));
    }
    file("config/SD/My Reader.conf", "title=Books\nmode=system\n");
    assert(!unlink("config/SD/New game.sh.conf"));
    assert(apps_scan(dir, apps) == 2 && !strcmp(apps[0].title, "Original"));
    assert(!strcmp(apps[1].title, "Reader") && apps[1].bundle);
    assert(!unlink("config/SD/My Reader.conf"));
    app_profile_sd("My Reader", true, &p);
    assert(!p.title[0] && !p.nargs && p.cwd == APP_CWD_BASE);
    close(dir);
    puts("PASS: editable app profiles, CRLF, user arguments, reset, scope and privilege fallback");
}
