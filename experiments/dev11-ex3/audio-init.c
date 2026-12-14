// SPDX-License-Identifier: GPL-2.0-or-later
/* Set a low starting volume and unmute the mainline suniv headphone output. */
#include <fcntl.h>
#include <sound/asound.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int set_playback(int fd, const char *name, long level, snd_ctl_elem_type_t type)
{
    struct snd_ctl_elem_info info = {0};
    struct snd_ctl_elem_value value = {0};
    info.id.iface = SNDRV_CTL_ELEM_IFACE_MIXER;
    snprintf((char *)info.id.name, sizeof info.id.name, "%s", name);
    if (ioctl(fd, SNDRV_CTL_IOCTL_ELEM_INFO, &info) < 0 ||
        info.type != type || !info.count ||
        info.count > sizeof value.value.integer.value / sizeof value.value.integer.value[0])
        return -1;
    if (type == SNDRV_CTL_ELEM_TYPE_INTEGER &&
        (level < info.value.integer.min || level > info.value.integer.max))
        return -1;
    value.id = info.id;
    for (unsigned int i = 0; i < info.count; ++i)
        value.value.integer.value[i] = level;
    return ioctl(fd, SNDRV_CTL_IOCTL_ELEM_WRITE, &value);
}

int main(void)
{
    int fd = open("/dev/snd/controlC0", O_RDWR | O_CLOEXEC);
    if (fd < 0)
        return 1;
    int rc = set_playback(fd, "Headphone Playback Volume", 10, SNDRV_CTL_ELEM_TYPE_INTEGER) ||
             set_playback(fd, "Headphone Playback Switch", 1, SNDRV_CTL_ELEM_TYPE_BOOLEAN);
    close(fd);
    return rc;
}
