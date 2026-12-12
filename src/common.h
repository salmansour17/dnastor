/* Shared constants, small helpers and the MPI / OpenMP shims.
 *
 * Build flags decide the mode:
 *   (none)               serial baseline
 *   -fopenmp             OpenMP only
 *   -DUSE_MPI            MPI only
 *   -DUSE_MPI -fopenmp   hybrid (main configuration)
 */
#ifndef DNASTOR_COMMON_H
#define DNASTOR_COMMON_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#ifdef USE_MPI
#include <mpi.h>
#endif
#ifdef _OPENMP
#include <omp.h>
#endif

/* Oligo layout: [index 4 B][payload 24 B][RS parity nsym B] */
#define INDEX_BYTES   4
#define PAYLOAD_BYTES 24
#define MSG_BYTES     (INDEX_BYTES + PAYLOAD_BYTES)   /* RS message length k */
#define MAX_NSYM      32
#define MAX_CW_BYTES  (MSG_BYTES + MAX_NSYM)
#define MAX_BASES     (MAX_CW_BYTES * 4)
#define READ_SLACK    16                              /* room for insertions */
#define MAX_READ      (MAX_BASES + READ_SLACK)
#define MAX_COPIES    63

/* Read status after decoding */
enum { RD_FAIL = 0, RD_FAST = 1, RD_REPAIRED = 2 };

/* Run parameters (filled from the command line) */
typedef struct {
    const char *input;        /* input file, or NULL with synthetic_mb > 0 */
    const char *output;       /* optional decoded output file */
    const char *csv;          /* optional CSV file to append one result row */
    const char *label;        /* free text tag for the CSV row */
    double synthetic_mb;      /* generate this many MiB in memory instead of reading */
    double coverage;          /* mean read copies per oligo (Poisson) */
    double p_sub, p_ins, p_del;
    int nsym;                 /* RS parity bytes */
    int repair;               /* 1 = try single indel repair */
    int repair_dedup;         /* 1 = skip duplicate repair candidates (optimized), 0 = naive */
    int io_mode;              /* output write: 0 MPI-IO collective, 1 MPI-IO independent, 2 gather on rank 0 */
    int io_bench;             /* 1 = only time writing the input to --output (E10) */
    uint64_t seed;
} config_t;

/* Wall clock in seconds */
static inline double now_s(void) {
#if defined(USE_MPI)
    return MPI_Wtime();
#elif defined(_OPENMP)
    return omp_get_wtime();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + 1e-9 * (double)ts.tv_nsec;
#endif
}

static inline void *xmalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    if (!p) { fprintf(stderr, "dnastor: out of memory (%zu bytes)\n", n); exit(2); }
    return p;
}

static inline void *xcalloc(size_t n, size_t sz) {
    void *p = calloc(n ? n : 1, sz ? sz : 1);
    if (!p) { fprintf(stderr, "dnastor: out of memory (%zu x %zu bytes)\n", n, sz); exit(2); }
    return p;
}

#endif
