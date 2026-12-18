#include "theme.h"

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
    int dir = open(argv[1], O_RDONLY | O_DIRECTORY);
    assert(dir >= 0 && theme_count == 29);
    assert(theme_read_at(dir) == 0);
    assert(theme_find("mono") == 0);
    replace(dir, "flip\n", 5);
    assert(theme_read_at(dir) == 1 && themes[1].accent == 0xd9ec86);
    assert(!theme_write_at(-1, 1));
    for (unsigned i = 0; i < theme_count; ++i) {
        assert(theme_find(themes[i].id) == (int)i);
        assert(theme_write_at(dir, i));
        assert(theme_read_at(dir) == i);
    }
    assert(!theme_write_at(dir, theme_count) && theme_read_at(dir) == theme_count - 1);
    replace(dir, "unknown\n", 8);
    assert(theme_read_at(dir) == 0);
    replace(dir, "ayu\0extra\n", 10);
    assert(theme_read_at(dir) == 0);
    assert(unlinkat(dir, ".flip-theme", 0) == 0);
    assert(symlinkat("/dev/zero", dir, ".flip-theme") == 0 && theme_read_at(dir) == 0);
    assert(theme_write_at(dir, 2) && theme_read_at(dir) == 2);
    assert(close(dir) == 0);
    puts("PASS: all 29 IDs, atomic save/reload and default fallback on bad files");
}
