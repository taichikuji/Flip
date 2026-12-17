#ifndef FLIP_LAUNCH_CONFIG_H
#define FLIP_LAUNCH_CONFIG_H

#include <string.h>

static inline char *config_trim(char *s)
{
    s += strspn(s, " \t\r\n");
    size_t n = strlen(s);
    while (n && strchr(" \t\r\n", s[n - 1])) s[--n] = 0;
    return s;
}

#endif
