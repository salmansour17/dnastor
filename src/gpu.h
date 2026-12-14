/* GPU (CUDA) version of the decode step, used by the dnastor_gpu build. */
#ifndef DNASTOR_GPU_H
#define DNASTOR_GPU_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double setup;     /* CUDA context and table upload (first call only) */
    double h2d;       /* copy reads to the GPU */
    double kernel;    /* decode kernel */
    double d2h;       /* copy fragments, status and decode counts back */
    char device[128];
} gpu_times_t;

/* Decode nreads records of rec bytes each (uint16 length, then bases) with one
 * GPU thread per read. Same algorithm and tables as decode_read() on the CPU,
 * so results are identical. frags receives 28-byte records (uint32 index,
 * 24 payload bytes), status one RD_* code per read. Returns the total number
 * of Reed-Solomon decodes. */
long long gpu_decode_reads(const uint8_t *reads, size_t nreads, size_t rec, int repair, int dedup,
                           uint64_t n_oligos, int nsym, const uint8_t *mask,
                           void *frags, uint8_t *status, gpu_times_t *t);

#ifdef __cplusplus
}
#endif

#endif
