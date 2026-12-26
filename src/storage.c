/* First-boot storage allocator for marked Flip cards. */
#define _GNU_SOURCE
#include <fcntl.h>
#include <inttypes.h>
#include <linux/blkpg.h>
#include <linux/fs.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef FLIP_SYSTEM_MIB
#define FLIP_SYSTEM_MIB 128
#endif

enum { SECTOR = 512, HEADER = 4096, TABLE = 446, BOOT_LEN = 16384, ROOT_START = 18432,
       ROOT_LEN = FLIP_SYSTEM_MIB * 2048, SWAP_START = ROOT_START + ROOT_LEN,
       SWAP_LEN = 256 * 2048, DATA_START = SWAP_START + SWAP_LEN,
       MIN_DATA = 131072, PENDING = 0xda, FAT32_LBA = 0x0c };
// Coupled to build.py’s MBR signature; a previous Flip release is not a blank installer.
static const char marker[] = "FLPA", compact_marker[] = "FLPC";
static const unsigned char blank[HEADER];

static uint32_t get32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void put32(unsigned char *p, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i)
        p[i] = (unsigned char)(value >> (i * 8));
}

static bool extent(const unsigned char *p, unsigned boot, unsigned type,
                   uint32_t start, uint32_t length)
{
    return p[0] == boot && p[4] == type && get32(p + 8) == start
           && get32(p + 12) == length;
}

static bool recognizable(const unsigned char *s)
{
    return s[510] == 0x55 && s[511] == 0xaa;
}

static bool flip_fat(const unsigned char *s, uint32_t length)
{
    const uint32_t usable = get32(s + 32);
    // dosfstools can round down by a few sectors for FAT alignment.
    return recognizable(s) && s[11] == 0 && s[12] == 2 &&
           s[17] == 0 && s[18] == 0 && s[22] == 0 && s[23] == 0 &&
           usable >= MIN_DATA - 2048 && usable <= length && length - usable < 2048 &&
           (!memcmp(s + 71, "DATA       ", 11) ||
            !memcmp(s + 71, "FLIPDATA   ", 11)) &&
           !memcmp(s + 82, "FAT32   ", 8);
}

static bool save_sector(int fd, const unsigned char *s, off_t off)
{
    return pwrite(fd, s, SECTOR, off) == SECTOR && fsync(fd) == 0;
}

static bool flip_swap(const unsigned char *header)
{
    static const char label[16] = "SWAP", legacy[16] = "FLIPSWAP";
    // Match the page produced by mkswap --pagesize 4096 --uuid clear.
    return !memcmp(header + HEADER - 10, "SWAPSPACE2", 10) &&
           get32(header + 1024) == 1 &&
           get32(header + 1028) == SWAP_LEN * SECTOR / HEADER - 1 &&
           get32(header + 1032) == 0 &&
           !memcmp(header + 1036, blank, 16) &&
           (!memcmp(header + 1052, label, sizeof label) ||
            !memcmp(header + 1052, legacy, sizeof legacy));
}

static bool read_data_header(int fd, const char *path, bool fixture,
                             unsigned char *header)
{
    const off_t off = (off_t)DATA_START * SECTOR;
    if (fixture)
        return pread(fd, header, HEADER, off) == HEADER;

    // mkfs writes via P4. Bypass the parent disk's stale page cache.
    int direct = open(path, O_RDONLY | O_NOFOLLOW | O_DIRECT);
    if (direct < 0)
        return false;
    bool ok = pread(direct, header, HEADER, off) == HEADER;
    close(direct);
    return ok;
}

static bool activate_partition(int fd, uint32_t length, bool fixture)
{
    // Add only P4 to the live map, never rescan the mounted system partition.
    struct blkpg_partition part = {
        .start = (long long)DATA_START * SECTOR,
        .length = (long long)length * SECTOR,
        .pno = 4,
    };
    if (fixture) {
        printf("add %d %lld %lld\n", part.pno, part.start, part.length);
        return true;
    }
    struct blkpg_ioctl_arg request = {
        .op = BLKPG_ADD_PARTITION,
        .datalen = sizeof(part),
        .data = &part,
    };
    return ioctl(fd, BLKPG, &request) == 0;
}

// A fixture may exercise the complete sector operation, but cannot select a real block device.
static bool run(const char *action, const char *path, bool fixture)
{
    const bool prepare = !strcmp(action, "prepare"), finish = !strcmp(action, "finish");
    const bool activate = !strcmp(action, "activate"), swap = !strcmp(action, "swap");
    const bool initialize = !strcmp(action, "initialize"), probe = !strcmp(action, "probe");
    if (!prepare && !finish && !activate && !swap && !initialize && !probe)
        return false;
    int fd = open(path, (prepare || finish || initialize ? O_RDWR : O_RDONLY) | O_NOFOLLOW);
    if (fd < 0)
        return false;
    bool ok = false;
    struct stat mode;
    uint64_t bytes;
    int block_size = SECTOR;
    if (fstat(fd, &mode) != 0)
        goto done;
    if (fixture && S_ISREG(mode.st_mode)) {
        bytes = (uint64_t)mode.st_size;
    } else if (!fixture && S_ISBLK(mode.st_mode)) {
        if (ioctl(fd, BLKGETSIZE64, &bytes) || ioctl(fd, BLKSSZGET, &block_size))
            goto done;
    } else {
        goto done;
    }
    const uint64_t total = bytes / SECTOR;
    if (block_size != SECTOR || bytes % SECTOR ||
        total < (swap ? DATA_START : DATA_START + MIN_DATA) || total > UINT32_MAX)
        goto done;

    unsigned char mbr[SECTOR];
    _Alignas(HEADER) unsigned char header[HEADER];
    if (pread(fd, mbr, SECTOR, 0) != SECTOR || !recognizable(mbr) ||
        !extent(mbr + TABLE, 0x80, 0x0b, 2048, BOOT_LEN) ||
        !extent(mbr + TABLE + 16, 0, 0x83, ROOT_START, ROOT_LEN) ||
        !extent(mbr + TABLE + 32, 0, 0x82, SWAP_START, SWAP_LEN))
        goto done;
    unsigned char *p = mbr + TABLE + 48;
    if (!memcmp(mbr + 440, compact_marker, 4)) {
        // Only a freshly flashed compact image may clear the two headers.
        if (memcmp(p, blank, 16))
            goto done;
        if (probe) {
            puts("compact");
            ok = true;
        } else if (initialize) {
            // Linux swap-v1, with the same page as the full image's mkswap.
            memset(header, 0, HEADER);
            put32(header + 1024, 1);
            put32(header + 1028, SWAP_LEN * SECTOR / HEADER - 1);
            memcpy(header + 1052, "SWAP", 4);
            memcpy(header + HEADER - 10, "SWAPSPACE2", 10);
            if (pwrite(fd, header, HEADER, (off_t)SWAP_START * SECTOR) != HEADER ||
                pwrite(fd, blank, HEADER, (off_t)DATA_START * SECTOR) != HEADER ||
                fsync(fd))
                goto done;
            // Publish the ordinary layout only after both writes are durable.
            memcpy(mbr + 440, marker, 4);
            ok = save_sector(fd, mbr, 0);
        }
        goto done;
    }
    if (initialize || memcmp(mbr + 440, marker, 4))
        goto done;
    const uint32_t length = (uint32_t)((total - DATA_START) & ~UINT64_C(1));
    if (swap) {
        // Never hand the caller a swap extent overlapping an unexpected P4.
        if ((!memcmp(p, blank, 16) || extent(p, 0, PENDING, DATA_START, length) ||
             extent(p, 0, FAT32_LBA, DATA_START, length)) &&
            pread(fd, header, HEADER, (off_t)SWAP_START * SECTOR) == HEADER &&
            flip_swap(header)) {
            printf("%u %u\n", SWAP_START, SWAP_LEN);
            ok = true;
        }
        goto done;
    }
    if (!read_data_header(fd, path, fixture, header))
        goto done;
    const bool empty = !memcmp(header, blank, HEADER);
    if (!memcmp(p, blank, 16)) {
        // A missing entry is not evidence that the disk is empty. Check
        // through the standard FAT32 backup boot sector (sector 6).
        if (finish || activate || !empty)
            goto done;
        if (prepare) {
            p[1] = p[5] = 0xfe; p[2] = p[3] = p[6] = p[7] = 0xff;
            p[4] = PENDING;
            put32(p + 8, DATA_START);
            put32(p + 12, length);
            if (!save_sector(fd, mbr, 0))
                goto done;
            puts("reboot");
        } else {
            puts("new");
        }
        ok = true;
        goto done;
    }

    if (!extent(p, 0, PENDING, DATA_START, length) &&
        !extent(p, 0, FAT32_LBA, DATA_START, length))
        goto done;
    if (activate) {
        if (p[4] == PENDING && (flip_fat(header, length) || empty))
            ok = activate_partition(fd, length, fixture);
        goto done;
    }
    // A recognized pending filesystem can be mounted after an interrupted setup.
    // A finalized volume is never eligible for formatting, even if its header is damaged.
    if (flip_fat(header, length)) {
        if (finish && p[4] == PENDING) {
            p[4] = FAT32_LBA;
            if (!save_sector(fd, mbr, 0))
                goto done;
        }
        printf("%s %u %u\n", p[4] == PENDING ? "formatted" : "ready", DATA_START, length);
        ok = true;
    } else if (!finish && empty && p[4] == PENDING) {
        printf("blank %u %u\n", DATA_START, length);
        ok = true;
    }
done:
    close(fd);
    return ok;
}

int main(int argc, char **argv)
{
    bool fixture = argc == 4 && !strcmp(argv[1], "--fixture");
    if ((argc == 2 && run(argv[1], "/dev/mmcblk0", false)) ||
        (fixture && run(argv[2], argv[3], true)))
        return 0;
    fputs("Storage: unexpected layout or volume; no setup performed\n", stderr);
    return 1;
}
