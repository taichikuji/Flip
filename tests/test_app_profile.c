/* Test the same resolver used by Flip Launcher and the privileged helper. */
#define FLIP_FACTORY_APPS "./factory"
#define FLIP_USER_APPS "./config"
#include "../src/app-profile.c"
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
    puts("PASS: editable app profiles, CRLF, user arguments, reset, scope and privilege fallback");
}
