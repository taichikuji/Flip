#ifndef FLIP_KEYPAD_H
#define FLIP_KEYPAD_H
#include <linux/input.h>
#include <stdint.h>

// ARM32 evdev uses 32-bit seconds and microseconds even with time64 libc.
struct flip_event {
    uint32_t seconds, microseconds;
    uint16_t type, code;
    int32_t value;
};
_Static_assert(sizeof(struct flip_event) == 16, "ARM32 evdev record size");
int keypad_open(void);
#endif
