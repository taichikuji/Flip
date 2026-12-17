#ifndef FLIP_APP_PROFILE_H
#define FLIP_APP_PROFILE_H

#include <stdbool.h>

#ifndef FLIP_FACTORY_APPS
#define FLIP_FACTORY_APPS "/etc/flip-profiles"
#endif
#ifndef FLIP_USER_APPS
#define FLIP_USER_APPS "/run/flip-data/Config/Apps"
#endif

enum { APP_PROFILE_ARGS = 8, APP_PROFILE_ARG = 96 };
enum app_cwd { APP_CWD_BASE, APP_CWD_DATA, APP_CWD_APPS };
struct app_profile {
    char target[96], title[32], description[46];
    char arg[APP_PROFILE_ARGS][APP_PROFILE_ARG];
    unsigned nargs;
    bool supervised;
    enum app_cwd cwd;
};
bool app_profile_builtin(const char *id, struct app_profile *p);
void app_profile_sd(const char *name, bool script_options, struct app_profile *p);
const char *app_profile_cwd(const struct app_profile *p);

#endif
