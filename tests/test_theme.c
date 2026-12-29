#include "theme.h"
#include "settings.h"

#undef NDEBUG
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void replace(int dir, const char *content, size_t len)
{
    int fd = openat(dir, ".flip-theme", O_WRONLY | O_CREAT | O_TRUNC, 0600);
    assert(fd >= 0);
    assert(write(fd, content, len) == (ssize_t)len);
    assert(close(fd) == 0);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    assert(!chdir(argv[1]) && !mkdir(DATA, 0755));
    assert(!close(creat(MOUNTED, 0644)));
    int dir = open(DATA, O_RDONLY | O_DIRECTORY);
    assert(dir >= 0 && theme_count == 29);
    assert(theme_load() == 0);
    assert(theme_find("mono") == 0);
    replace(dir, "flip\n", 5);
    assert(theme_load() == 1 && themes[1].accent == 0xd9ec86);
    assert(!mkdir(MTP, 0700) && !theme_save(1) && !rmdir(MTP));
    for (unsigned i = 0; i < theme_count; ++i) {
        assert(theme_find(themes[i].id) == (int)i);
        assert(theme_save(i));
        assert(theme_load() == i);
    }
    assert(!theme_save(theme_count) && theme_load() == theme_count - 1);
    assert(!unlink(SETTINGS));
    replace(dir, "unknown\n", 8);
    assert(theme_load() == 0);
    replace(dir, "ayu\0extra\n", 10);
    assert(theme_load() == 0);
    assert(unlinkat(dir, ".flip-theme", 0) == 0);
    assert(symlinkat("/dev/zero", dir, ".flip-theme") == 0 && theme_load() == 0);
    assert(theme_save(2) && theme_load() == 2);
    assert(close(dir) == 0);
    puts("PASS: all 29 IDs, atomic save/reload and default fallback on bad files");
}
