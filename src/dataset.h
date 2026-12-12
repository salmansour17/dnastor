/* Synthetic "simulation output": a smooth 2D float32 field plus a little noise.
 * Any byte range can be generated independently, so every rank can create its
 * own part of a dataset without reading a file.
 */
#ifndef DNASTOR_DATASET_H
#define DNASTOR_DATASET_H

#include <stdint.h>
#include <stddef.h>

void synth_fill(uint64_t seed, uint64_t byte_off, size_t nbytes, uint8_t *out);

#endif
