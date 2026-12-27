#ifndef FLIP_CONFIG_PROOF_H
#define FLIP_CONFIG_PROOF_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CONFIG_WRITTEN "config-written"
struct config_proof { uint64_t bytes, hash; };

// A streaming fingerprint detects accidental changes between writer close and
// promotion. It is not a signature or a guarantee against SD corruption.
static inline bool config_proof(FILE *f, struct config_proof *proof)
{
    unsigned char buf[1024];
    *proof = (struct config_proof){0, UINT64_C(14695981039346656037)};
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f))) {
        if (memchr(buf, 0, n)) return false;
        proof->bytes += n;
        for (size_t i = 0; i < n; ++i)
            proof->hash = (proof->hash ^ buf[i]) * UINT64_C(1099511628211);
    }
    return proof->bytes && !ferror(f);
}

static inline bool same_proof(struct config_proof a, struct config_proof b)
{
    return a.bytes == b.bytes && a.hash == b.hash;
}
#endif
