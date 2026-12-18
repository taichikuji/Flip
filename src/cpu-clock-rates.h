#ifndef FLIP_CPU_CLOCK_RATES_H
#define FLIP_CPU_CLOCK_RATES_H

#ifndef FLIP_CPU_CLOCK_RATE
#define FLIP_CPU_CLOCK_RATE "/sys/kernel/flip_cpu_clock/rate"
#endif

/* Keep the experimental maximum at MiyooCFW's default, not its OC maximum. */
static const unsigned int flip_cpu_mhz[] = {528, 600, 648, 672, 696, 720};

static inline int flip_cpu_supported(unsigned int mhz)
{
    unsigned int i;
    for (i = 0; i < sizeof(flip_cpu_mhz) / sizeof(*flip_cpu_mhz); i++)
        if (flip_cpu_mhz[i] == mhz)
            return 1;
    return 0;
}

#endif
