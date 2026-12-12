#include "common.h"
#include "channel.h"
#include "rng.h"

int channel_copies(uint64_t seed, uint64_t gid, double coverage) {
    rng_t r = rng_stream(seed, gid, 0);
    return rng_poisson(&r, coverage, MAX_COPIES);
}

int channel_read(uint64_t seed, uint64_t gid, int copy, const uint8_t *bases, int len,
                 double p_sub, double p_ins, double p_del, uint8_t *out) {
    rng_t r = rng_stream(seed, gid, (uint64_t)copy + 1);
    const double t_del = p_del, t_ins = p_del + p_ins, t_sub = p_del + p_ins + p_sub;
    int n = 0;
    for (int i = 0; i < len; i++) {
        double u = rng_uniform(&r);
        if (u < t_del) continue;                                   /* deletion */
        if (u < t_ins && n < MAX_READ) out[n++] = (uint8_t)(rng_next(&r) & 3); /* insertion */
        if (n >= MAX_READ) break;
        if (u >= t_ins && u < t_sub)                                /* substitution */
            out[n++] = (uint8_t)((bases[i] + 1 + rng_next(&r) % 3) & 3);
        else
            out[n++] = bases[i];
    }
    return n;
}
