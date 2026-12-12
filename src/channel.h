/* Simulated synthesis + sequencing channel.
 *
 * Each oligo gets Poisson(coverage) read copies (0 copies = dropout). Each copy
 * passes through an insertion / deletion / substitution channel with per-base
 * rates. All randomness is keyed by (seed, global oligo id, copy number).
 */
#ifndef DNASTOR_CHANNEL_H
#define DNASTOR_CHANNEL_H

#include <stdint.h>

int channel_copies(uint64_t seed, uint64_t gid, double coverage);

/* Produce one noisy copy into out (room for MAX_READ bases). Returns its length. */
int channel_read(uint64_t seed, uint64_t gid, int copy, const uint8_t *bases, int len,
                 double p_sub, double p_ins, double p_del, uint8_t *out);

#endif
