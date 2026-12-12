/* Counter-based random numbers.
 *
 * Every random event is drawn from a stream keyed by (seed, a, b), for example
 * (seed, global oligo id, copy number). The result therefore does not depend on
 * how many MPI ranks or OpenMP threads run or in which order work is done:
 * parallel runs reproduce the serial run exactly.
 */
#ifndef DNASTOR_RNG_H
#define DNASTOR_RNG_H

#include <stdint.h>
#include <math.h>

static inline uint64_t mix64(uint64_t z) {
    z += 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

typedef struct { uint64_t s; } rng_t;

static inline rng_t rng_stream(uint64_t seed, uint64_t a, uint64_t b) {
    rng_t r;
    r.s = mix64(seed ^ mix64(a * 0xD1B54A32D192ED03ULL + mix64(b + 0x632BE59BD9B4E019ULL)));
    return r;
}

static inline uint64_t rng_next(rng_t *r) {
    r->s += 0x9E3779B97F4A7C15ULL;
    uint64_t z = r->s;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

/* Uniform double in [0, 1) */
static inline double rng_uniform(rng_t *r) {
    return (double)(rng_next(r) >> 11) * (1.0 / 9007199254740992.0);
}

/* Poisson(lambda) by multiplication (fine for lambda up to ~30), capped. */
static inline int rng_poisson(rng_t *r, double lambda, int cap) {
    double limit = exp(-lambda), p = 1.0;
    int k = 0;
    do { k++; p *= rng_uniform(r); } while (p > limit && k <= cap);
    k -= 1;
    return k > cap ? cap : k;
}

#endif
