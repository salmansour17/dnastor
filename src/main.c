/* dnastor: parallel DNA archival storage simulator.
 *
 * Pipeline per run:
 *   read     load (or generate) this rank's block of the input
 *   encode   bytes -> RS codeword -> whitening -> bases, one oligo per 24 B
 *   channel  Poisson read copies with insertion / deletion / substitution errors
 *   shuffle  send every read to a pseudo-random rank (unordered sequencing pool)
 *   decode   RS decode each read, repair single indels
 *   route    send each recovered fragment to the rank that owns it
 *   vote     majority vote per fragment, rebuild the block, compare with input
 *   write    optional output file
 *
 * One CSV row per run (rank 0) holds the configuration, read statistics,
 * recovery result and per-phase times (max and mean over ranks).
 */
#include <string.h>
#include <math.h>
#include "common.h"
#include "rng.h"
#include "rs.h"
#include "codec.h"
#include "channel.h"
#include "dataset.h"
#ifdef USE_CUDA
#include "gpu.h"
#endif

#if defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#include <sys/resource.h>
#define HAVE_POSIX 1
#endif

#ifndef GIT_HASH
#define GIT_HASH "unknown"
#endif

enum { PH_READ, PH_ENCODE, PH_CHANNEL, PH_SHUFFLE, PH_DECODE, PH_ROUTE, PH_VOTE, PH_WRITE, NPH };
static const char *PH_NAME[NPH] = { "read", "encode", "channel", "shuffle", "decode", "route", "vote", "write" };

typedef struct { uint32_t idx; uint8_t payload[PAYLOAD_BYTES]; } frag_t;   /* recovered fragment */

static int g_rank = 0, g_size = 1;

static void finish(int code) {
#ifdef USE_MPI
    if (code) MPI_Abort(MPI_COMM_WORLD, code);
    MPI_Finalize();
#endif
    exit(code);
}

static void die(const char *msg) {
    if (g_rank == 0) fprintf(stderr, "dnastor: %s\n", msg);
    finish(1);
}

enum { IO_COLLECTIVE = 0, IO_INDEPENDENT = 1, IO_GATHER = 2 };

static const char *io_name(int mode) {
#ifdef USE_MPI
    static const char *NAME[] = { "collective", "independent", "gather" };
    return NAME[mode];
#else
    (void)mode;
    return "posix";                       /* no MPI: one plain fwrite */
#endif
}

static void usage(void) {
    if (g_rank) return;
    printf(
        "usage: dnastor (--input FILE | --synthetic-mb MB) [options]\n"
        "  --output FILE      write the decoded data\n"
        "  --csv FILE         append one result row\n"
        "  --label TEXT       tag stored in the CSV row\n"
        "  --coverage X       mean read copies per oligo (default 10)\n"
        "  --p-sub P          substitution rate per base (default 0.005)\n"
        "  --p-ins P          insertion rate per base (default 0.0005)\n"
        "  --p-del P          deletion rate per base (default 0.0005)\n"
        "  --nsym N           Reed-Solomon parity bytes, even, 2..32 (default 12)\n"
        "  --no-repair        do not try to repair reads with one indel\n"
        "  --repair-mode M    dedup (default, skips repeated candidates) or naive (tries all)\n"
        "  --io M             how MPI writes --output: collective (default), independent, gather\n"
        "  --io-bench         only time writing the input to --output, then stop (E10)\n"
        "  --seed S           random seed (default 42)\n"
        "OpenMP schedule of the decode loop: set OMP_SCHEDULE (static, dynamic,64, guided).\n");
}

static void parse_args(int argc, char **argv, config_t *c) {
    memset(c, 0, sizeof *c);
    c->label = "";
    c->coverage = 10.0;
    c->p_sub = 0.005; c->p_ins = 0.0005; c->p_del = 0.0005;
    c->nsym = 12;
    c->repair = 1;
    c->repair_dedup = 1;
    c->seed = 42;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        int more = i + 1 < argc;
#define NEXT() (more ? argv[++i] : (die("missing value after option"), ""))
        if (!strcmp(a, "--input")) c->input = NEXT();
        else if (!strcmp(a, "--synthetic-mb")) c->synthetic_mb = atof(NEXT());
        else if (!strcmp(a, "--output")) c->output = NEXT();
        else if (!strcmp(a, "--csv")) c->csv = NEXT();
        else if (!strcmp(a, "--label")) c->label = NEXT();
        else if (!strcmp(a, "--coverage")) c->coverage = atof(NEXT());
        else if (!strcmp(a, "--p-sub")) c->p_sub = atof(NEXT());
        else if (!strcmp(a, "--p-ins")) c->p_ins = atof(NEXT());
        else if (!strcmp(a, "--p-del")) c->p_del = atof(NEXT());
        else if (!strcmp(a, "--nsym")) c->nsym = atoi(NEXT());
        else if (!strcmp(a, "--no-repair")) c->repair = 0;
        else if (!strcmp(a, "--repair-mode")) {
            const char *m = NEXT();
            if (!strcmp(m, "dedup")) c->repair_dedup = 1;
            else if (!strcmp(m, "naive")) c->repair_dedup = 0;
            else die("--repair-mode must be dedup or naive");
        }
        else if (!strcmp(a, "--io")) {
            const char *m = NEXT();
            if (!strcmp(m, "collective")) c->io_mode = IO_COLLECTIVE;
            else if (!strcmp(m, "independent")) c->io_mode = IO_INDEPENDENT;
            else if (!strcmp(m, "gather")) c->io_mode = IO_GATHER;
            else die("--io must be collective, independent or gather");
        }
        else if (!strcmp(a, "--io-bench")) c->io_bench = 1;
        else if (!strcmp(a, "--seed")) c->seed = strtoull(NEXT(), NULL, 10);
        else if (!strcmp(a, "--help") || !strcmp(a, "-h")) { usage(); finish(0); }
        else { usage(); die("unknown option"); }
#undef NEXT
    }
    if (!c->input && c->synthetic_mb <= 0) { usage(); die("give --input FILE or --synthetic-mb MB"); }
    if (c->io_bench && !c->output) die("--io-bench needs --output FILE");
    if (c->nsym < 2 || c->nsym > MAX_NSYM || c->nsym % 2) die("--nsym must be even and between 2 and 32");
    if (c->coverage <= 0 || c->coverage > 30) die("--coverage must be in (0, 30]");
    if (c->p_sub < 0 || c->p_ins < 0 || c->p_del < 0 || c->p_sub + c->p_ins + c->p_del >= 1) die("error rates must be >= 0 and sum to < 1");
}

/* First oligo owned by rank r when M oligos are split in contiguous blocks. */
static inline uint64_t block_start(uint64_t M, int P, int r) { return M * (uint64_t)r / (uint64_t)P; }

#ifdef USE_MPI
static inline int owner_of(uint64_t idx, uint64_t M, int P) {
    int r = (int)((idx * (uint64_t)P) / M);
    if (r >= P) r = P - 1;
    while (r + 1 < P && block_start(M, P, r + 1) <= idx) r++;
    while (r > 0 && block_start(M, P, r) > idx) r--;
    return r;
}
#endif

/* Position-aware checksum that can be summed across ranks in any split. */
static uint64_t fingerprint(const uint8_t *buf, size_t n, uint64_t off) {
    uint64_t s = 0;
    for (size_t i = 0; i < n; i++) s += mix64(((off + i) << 8) | buf[i]);
    return s;
}

/* Write free text as one CSV field: quoted when it holds a comma, quote or line break. */
static void csv_text(FILE *f, const char *s) {
    if (!strpbrk(s, ",\"\r\n")) { fputs(s, f); return; }
    fputc('"', f);
    for (; *s; s++) {
        if (*s == '"') fputc('"', f);
        fputc(*s, f);
    }
    fputc('"', f);
}

static int frag_cmp(const void *a, const void *b) {
    const frag_t *x = a, *y = b;
    if (x->idx != y->idx) return x->idx < y->idx ? -1 : 1;
    return memcmp(x->payload, y->payload, PAYLOAD_BYTES);
}

#ifdef USE_MPI
static void check_int(uint64_t v, const char *what) {
    if (v > 2147483647ULL) {
        fprintf(stderr, "dnastor: %s exceeds 2 GiB per rank; use more ranks or a smaller input\n", what);
        MPI_Abort(MPI_COMM_WORLD, 4);
    }
}

/* Generic all-to-all of fixed-size records. dest[i] is the target rank of record i.
 * Returns a newly allocated buffer and sets *nrecv. */
static uint8_t *exchange(const uint8_t *recs, size_t nrec, size_t rsz, const int *dest, size_t *nrecv) {
    int P = g_size;
    int *scnt = xcalloc((size_t)P, sizeof(int)), *rcnt = xcalloc((size_t)P, sizeof(int));
    int *sdsp = xcalloc((size_t)P, sizeof(int)), *rdsp = xcalloc((size_t)P, sizeof(int));
    uint64_t *nper = xcalloc((size_t)P, sizeof(uint64_t));
    for (size_t i = 0; i < nrec; i++) nper[dest[i]]++;
    uint64_t acc = 0;
    for (int r = 0; r < P; r++) {
        check_int(nper[r] * rsz, "send block");
        scnt[r] = (int)(nper[r] * rsz);
        check_int(acc, "send buffer");
        sdsp[r] = (int)acc;
        acc += nper[r] * rsz;
    }
    uint8_t *sbuf = xmalloc(acc);
    uint64_t *fill = xcalloc((size_t)P, sizeof(uint64_t));
    for (size_t i = 0; i < nrec; i++) {
        int r = dest[i];
        memcpy(sbuf + sdsp[r] + fill[r], recs + i * rsz, rsz);
        fill[r] += rsz;
    }
    MPI_Alltoall(scnt, 1, MPI_INT, rcnt, 1, MPI_INT, MPI_COMM_WORLD);
    uint64_t racc = 0;
    for (int r = 0; r < P; r++) { check_int(racc, "receive buffer"); rdsp[r] = (int)racc; racc += (uint64_t)rcnt[r]; }
    uint8_t *rbuf = xmalloc(racc);
    MPI_Alltoallv(sbuf, scnt, sdsp, MPI_BYTE, rbuf, rcnt, rdsp, MPI_BYTE, MPI_COMM_WORLD);
    free(sbuf); free(fill); free(nper); free(scnt); free(rcnt); free(sdsp); free(rdsp);
    *nrecv = racc / rsz;
    return rbuf;
}
#endif

static const char *mode_name(void) {
#if defined(USE_MPI) && defined(_OPENMP)
    return "hybrid";
#elif defined(USE_MPI)
    return "mpi";
#elif defined(_OPENMP)
    return "omp";
#elif defined(USE_CUDA)
    return "gpu";
#else
    return "serial";
#endif
}

/* Push a written stdio file from the page cache to the storage device, so the
 * time measured is a real write and not a copy into memory. 1 on success. */
static int flush_to_disk(FILE *f) {
    if (fflush(f) != 0) return 0;
#ifdef HAVE_POSIX
    if (fsync(fileno(f)) != 0) return 0;
#endif
    return 1;
}

/* Write this rank's block [b0, b0 + nbytes) of an output file of `total` bytes.
 *   collective   MPI_File_write_at_all: ranks write together, MPI may merge requests
 *   independent  MPI_File_write_at: every rank writes on its own
 *   gather       MPI_Gatherv to rank 0, which writes the whole file with fwrite
 * Every mode syncs the file to storage before returning. */
static void write_block(const char *path, int io_mode, const uint8_t *buf, size_t nbytes, uint64_t b0, uint64_t total) {
#ifdef USE_MPI
    check_int(nbytes, "output block");
    if (io_mode == IO_GATHER) {
        check_int(total, "gathered output (use --io collective for files over 2 GiB)");
        int n = (int)nbytes, ok = 1;
        int *cnt = NULL, *dsp = NULL;
        uint8_t *all = NULL;
        if (g_rank == 0) {
            cnt = xmalloc((size_t)g_size * sizeof(int));
            dsp = xmalloc((size_t)g_size * sizeof(int));
            all = xmalloc((size_t)total);
        }
        MPI_Gather(&n, 1, MPI_INT, cnt, 1, MPI_INT, 0, MPI_COMM_WORLD);
        if (g_rank == 0) {
            int acc = 0;
            for (int r = 0; r < g_size; r++) { dsp[r] = acc; acc += cnt[r]; }
        }
        MPI_Gatherv(buf, n, MPI_BYTE, all, cnt, dsp, MPI_BYTE, 0, MPI_COMM_WORLD);
        if (g_rank == 0) {
            FILE *f = fopen(path, "wb");
            ok = f && fwrite(all, 1, (size_t)total, f) == (size_t)total && flush_to_disk(f);
            if (f) fclose(f);
            free(all); free(cnt); free(dsp);
        }
        MPI_Bcast(&ok, 1, MPI_INT, 0, MPI_COMM_WORLD);
        if (!ok) die("cannot write output file");
        return;
    }
    MPI_File fh;
    int rc = MPI_File_open(MPI_COMM_WORLD, path, MPI_MODE_CREATE | MPI_MODE_WRONLY, MPI_INFO_NULL, &fh);
    if (rc != MPI_SUCCESS) {
        char why[MPI_MAX_ERROR_STRING];
        int len = 0;
        MPI_Error_string(rc, why, &len);
        fprintf(stderr, "dnastor: rank %d cannot open output file %s: %s\n", g_rank, path, why);
        finish(1);
    }
    MPI_File_set_size(fh, (MPI_Offset)total);        /* drop any old, longer contents */
    if (io_mode == IO_INDEPENDENT)
        MPI_File_write_at(fh, (MPI_Offset)b0, buf, (int)nbytes, MPI_BYTE, MPI_STATUS_IGNORE);
    else
        MPI_File_write_at_all(fh, (MPI_Offset)b0, buf, (int)nbytes, MPI_BYTE, MPI_STATUS_IGNORE);
    MPI_File_sync(fh);                                /* to storage, not only the page cache */
    MPI_File_close(&fh);
#else
    (void)io_mode; (void)b0; (void)total;
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(buf, 1, nbytes, f) != nbytes || !flush_to_disk(f)) die("cannot write output file");
    fclose(f);
#endif
}

/* --io-bench (E10): time only writing the input data to --output with the chosen
 * --io mode. The time runs from a barrier before the write to a barrier after it,
 * so it is the time of the slowest rank. */
static void io_bench(const config_t *c, const uint8_t *data, size_t nbytes, uint64_t b0, uint64_t total) {
#ifdef USE_MPI
    MPI_Barrier(MPI_COMM_WORLD);
#endif
    double t0 = now_s();
    write_block(c->output, c->io_mode, data, nbytes, b0, total);
#ifdef USE_MPI
    MPI_Barrier(MPI_COMM_WORLD);
#endif
    double t = now_s() - t0;
    if (g_rank != 0) return;
    double mib = total / 1048576.0;
    printf("io-bench %s | %d rank(s) | %s | %.2f MiB in %.4f s = %.1f MiB/s\n",
           mode_name(), g_size, io_name(c->io_mode), mib, t, t > 0 ? mib / t : 0.0);
    if (!c->csv) return;
    FILE *probe = fopen(c->csv, "r");
    int fresh = (probe == NULL);
    if (probe) fclose(probe);
    FILE *f = fopen(c->csv, "a");
    if (!f) { fprintf(stderr, "dnastor: cannot open %s\n", c->csv); return; }
    if (fresh) fprintf(f, "label,job_id,host,commit,mode,ranks,io_mode,output_mib,t_write,mib_per_s\n");
    const char *job = getenv("SLURM_JOB_ID");
    char host[128] = "unknown";
#ifdef HAVE_POSIX
    gethostname(host, sizeof host);
#endif
    csv_text(f, c->label);
    fprintf(f, ",%s,%s,%s,%s,%d,%s,%.3f,%.6f,%.2f\n", job ? job : "", host, GIT_HASH, mode_name(), g_size,
            io_name(c->io_mode), mib, t, t > 0 ? mib / t : 0.0);
    fclose(f);
}

static void schedule_name(char *buf, size_t n) {
#ifdef _OPENMP
    omp_sched_t kind; int chunk;
    omp_get_schedule(&kind, &chunk);
    const char *k = "other";
    switch ((int)kind & 0xff) {
        case omp_sched_static:  k = "static"; break;
        case omp_sched_dynamic: k = "dynamic"; break;
        case omp_sched_guided:  k = "guided"; break;
        case omp_sched_auto:    k = "auto"; break;
        default: break;
    }
    snprintf(buf, n, "%s:%d", k, chunk);
#else
    snprintf(buf, n, "none");
#endif
}

int main(int argc, char **argv) {
#ifdef USE_MPI
    int provided;
    MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);
    MPI_Comm_rank(MPI_COMM_WORLD, &g_rank);
    MPI_Comm_size(MPI_COMM_WORLD, &g_size);
#endif
    config_t cfg;
    parse_args(argc, argv, &cfg);
    rs_init();
    codec_init(cfg.nsym);
    codec_set_repair_mode(cfg.repair_dedup);

    const int P = g_size, rank = g_rank;
    const int L = codec_bases();
    double T[NPH] = {0};
#ifdef USE_CUDA
    gpu_times_t gpu_t;
#endif
    double t_all = now_s(), t0;

    /* ---- input size ---- */
    uint64_t total = 0;
    if (cfg.input) {
        if (rank == 0) {
            FILE *f = fopen(cfg.input, "rb");
            if (f && fseeko(f, 0, SEEK_END) == 0) total = (uint64_t)ftello(f);
            if (f) fclose(f);
        }
#ifdef USE_MPI
        MPI_Bcast(&total, 1, MPI_UINT64_T, 0, MPI_COMM_WORLD);
#endif
        if (total == 0) die("input file missing or empty");
    } else {
        total = (uint64_t)(cfg.synthetic_mb * 1048576.0);
    }
    const uint64_t M = (total + PAYLOAD_BYTES - 1) / PAYLOAD_BYTES;     /* oligos */
    if (M > 0xFFFFFFFFULL) die("input too large for a 32-bit fragment index");
    const uint64_t o0 = block_start(M, P, rank), o1 = block_start(M, P, rank + 1);
    const size_t nloc = (size_t)(o1 - o0);
    const uint64_t b0 = o0 * PAYLOAD_BYTES;
    const uint64_t b1 = (o1 * PAYLOAD_BYTES < total) ? o1 * PAYLOAD_BYTES : total;
    const size_t nbytes = (size_t)(b1 - b0);

    /* ---- read ---- */
    t0 = now_s();
    uint8_t *data = xcalloc(nloc * PAYLOAD_BYTES, 1);
    if (cfg.input) {
        FILE *f = fopen(cfg.input, "rb");
        if (!f || fseeko(f, (off_t)b0, SEEK_SET) != 0 || fread(data, 1, nbytes, f) != nbytes) {
            fprintf(stderr, "dnastor: rank %d could not read its block\n", rank);
            finish(1);
        }
        fclose(f);
    } else {
        synth_fill(cfg.seed, b0, nbytes, data);
    }
    T[PH_READ] = now_s() - t0;
    if (cfg.io_bench) {
        io_bench(&cfg, data, nbytes, b0, total);
        free(data);
        finish(0);
    }

    /* ---- encode ---- */
    t0 = now_s();
    uint8_t *oligos = xmalloc(nloc * (size_t)L);
    #pragma omp parallel for schedule(static)
    for (size_t i = 0; i < nloc; i++)
        encode_oligo((uint32_t)(o0 + i), data + i * PAYLOAD_BYTES, oligos + i * (size_t)L);
    T[PH_ENCODE] = now_s() - t0;

    double gc_sum = 0; int run_max = 0; long long gc_samples = 0;
    for (size_t i = 0; i < nloc; i += (nloc / 1000 + 1)) {      /* sample of oligos */
        double gc; int run;
        oligo_stats(oligos + i * (size_t)L, L, &gc, &run);
        gc_sum += gc; gc_samples++;
        if (run > run_max) run_max = run;
    }

    /* ---- channel ---- */
    t0 = now_s();
    uint8_t *ncopy = xmalloc(nloc ? nloc : 1);
    #pragma omp parallel for schedule(static)
    for (size_t i = 0; i < nloc; i++) ncopy[i] = (uint8_t)channel_copies(cfg.seed, o0 + i, cfg.coverage);
    size_t *first = xmalloc((nloc + 1) * sizeof(size_t));
    first[0] = 0;
    for (size_t i = 0; i < nloc; i++) first[i + 1] = first[i] + ncopy[i];
    size_t nreads = first[nloc];

    const size_t REC = 2 + MAX_READ;              /* record: uint16 length + bases */
    uint8_t *reads = xmalloc(nreads * REC);
    #pragma omp parallel for schedule(static)
    for (size_t i = 0; i < nloc; i++) {
        for (int c = 0; c < ncopy[i]; c++) {
            uint8_t *rec = reads + (first[i] + (size_t)c) * REC;
            uint16_t len = (uint16_t)channel_read(cfg.seed, o0 + i, c, oligos + i * (size_t)L, L,
                                                  cfg.p_sub, cfg.p_ins, cfg.p_del, rec + 2);
            memcpy(rec, &len, 2);
        }
    }
    free(oligos);
    T[PH_CHANNEL] = now_s() - t0;

    /* ---- shuffle: reads go to a pseudo-random rank, like an unordered read pool ---- */
    t0 = now_s();
#ifdef USE_MPI
    if (P > 1) {
        int *dest = xmalloc((nreads ? nreads : 1) * sizeof(int));
        #pragma omp parallel for schedule(static)
        for (size_t i = 0; i < nloc; i++)
            for (int c = 0; c < ncopy[i]; c++)
                dest[first[i] + (size_t)c] = (int)(mix64(cfg.seed ^ (((o0 + i) << 6) | (uint64_t)c)) % (uint64_t)P);
        size_t nrecv;
        uint8_t *rbuf = exchange(reads, nreads, REC, dest, &nrecv);
        free(dest); free(reads);
        reads = rbuf; nreads = nrecv;
    }
#endif
    free(ncopy); free(first);
    T[PH_SHUFFLE] = now_s() - t0;

    /* ---- decode ---- */
    t0 = now_s();
    frag_t *frags = xmalloc((nreads ? nreads : 1) * sizeof(frag_t));
    uint8_t *status = xmalloc(nreads ? nreads : 1);
    long long n_fast = 0, n_rep = 0, n_fail = 0, n_att = 0;
#ifdef USE_CUDA
    /* the same decode, one GPU thread per read (src/gpu_decode.cu) */
    n_att = gpu_decode_reads(reads, nreads, REC, cfg.repair, cfg.repair_dedup, M, cfg.nsym, codec_mask(),
                             frags, status, &gpu_t);
    for (size_t r = 0; r < nreads; r++) {
        if (status[r] == RD_FAST) n_fast++; else if (status[r] == RD_REPAIRED) n_rep++; else n_fail++;
    }
#else
    #pragma omp parallel for schedule(runtime) reduction(+:n_fast,n_rep,n_fail,n_att)
    for (size_t r = 0; r < nreads; r++) {
        uint16_t len; long att = 0;
        memcpy(&len, reads + r * REC, 2);
        int st = decode_read(reads + r * REC + 2, len, cfg.repair, M, &frags[r].idx, frags[r].payload, &att);
        status[r] = (uint8_t)st;
        n_att += att;
        if (st == RD_FAST) n_fast++; else if (st == RD_REPAIRED) n_rep++; else n_fail++;
    }
#endif
    free(reads);
    size_t nok = 0;                                  /* compact the successful reads */
    for (size_t r = 0; r < nreads; r++) if (status[r] != RD_FAIL) frags[nok++] = frags[r];
    free(status);
    T[PH_DECODE] = now_s() - t0;

    /* ---- route recovered fragments to their owner rank ---- */
    t0 = now_s();
#ifdef USE_MPI
    if (P > 1) {
        int *dest = xmalloc((nok ? nok : 1) * sizeof(int));
        for (size_t i = 0; i < nok; i++) dest[i] = owner_of(frags[i].idx, M, P);
        size_t nrecv;
        frag_t *rb = (frag_t *)exchange((const uint8_t *)frags, nok, sizeof(frag_t), dest, &nrecv);
        free(dest); free(frags);
        frags = rb; nok = nrecv;
    }
#endif
    T[PH_ROUTE] = now_s() - t0;

    /* ---- vote and verify ---- */
    t0 = now_s();
    qsort(frags, nok, sizeof(frag_t), frag_cmp);
    uint8_t *out = xcalloc(nloc * PAYLOAD_BYTES, 1);
    uint8_t *got = xcalloc(nloc ? nloc : 1, 1);
    long long n_disagree = 0;
    for (size_t i = 0; i < nok; ) {
        size_t j = i, best_i = i, best_n = 0;
        while (j < nok && frags[j].idx == frags[i].idx) {
            size_t k = j;
            while (k < nok && frags[k].idx == frags[j].idx && !memcmp(frags[k].payload, frags[j].payload, PAYLOAD_BYTES)) k++;
            if (k - j > best_n) { best_n = k - j; best_i = j; }
            if (j != i) n_disagree++;
            j = k;
        }
        uint64_t idx = frags[i].idx;
        if (idx >= o0 && idx < o1) {
            memcpy(out + (idx - o0) * PAYLOAD_BYTES, frags[best_i].payload, PAYLOAD_BYTES);
            got[idx - o0] = 1;
        }
        i = j;
    }
    free(frags);
    long long n_lost = 0, n_wrong = 0;
    for (size_t i = 0; i < nloc; i++) n_lost += !got[i];
    for (size_t i = 0; i < nbytes; i++) n_wrong += (out[i] != data[i]);
    uint64_t fp_in = fingerprint(data, nbytes, b0), fp_out = fingerprint(out, nbytes, b0);
    free(got);
    T[PH_VOTE] = now_s() - t0;

    /* ---- optional output ---- */
    t0 = now_s();
    if (cfg.output) write_block(cfg.output, cfg.io_mode, out, nbytes, b0, total);
    T[PH_WRITE] = now_s() - t0;
    free(out); free(data);
    double t_total = now_s() - t_all;

    /* ---- gather statistics on rank 0 ---- */
    long long cnt[8] = { (long long)nreads, n_fast, n_rep, n_fail, n_att, n_lost, n_wrong, n_disagree };
    uint64_t fp[2] = { fp_in, fp_out };
    double rss_mb = 0;
#ifdef HAVE_POSIX
    struct rusage ru; getrusage(RUSAGE_SELF, &ru);
    rss_mb = ru.ru_maxrss / 1024.0;                  /* Linux reports KiB */
#endif
    double Tmax[NPH], Tsum[NPH], tot_max = t_total, rss_max = rss_mb;
    memcpy(Tmax, T, sizeof T); memcpy(Tsum, T, sizeof T);
#ifdef USE_MPI
    MPI_Reduce(rank ? cnt : MPI_IN_PLACE, cnt, 8, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(rank ? fp : MPI_IN_PLACE, fp, 2, MPI_UINT64_T, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(T, Tmax, NPH, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(T, Tsum, NPH, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(&t_total, &tot_max, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(&rss_mb, &rss_max, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
#endif

    if (rank == 0) {
        int threads = 1;
#ifdef _OPENMP
        threads = omp_get_max_threads();
#endif
        char sched[32]; schedule_name(sched, sizeof sched);
        double imb = Tsum[PH_DECODE] > 0 ? Tmax[PH_DECODE] / (Tsum[PH_DECODE] / P) : 1.0;
        const char *job = getenv("SLURM_JOB_ID");
        char host[128] = "unknown";
#ifdef HAVE_POSIX
        gethostname(host, sizeof host);
#endif
        const char *verdict = (cnt[6] == 0) ? "BIT-EXACT" : "MISMATCH";

        printf("dnastor %s | %d rank(s) x %d thread(s) | schedule %s | commit %s\n", mode_name(), P, threads, sched, GIT_HASH);
        printf("input   %.2f MiB, %llu oligos of %d bases, coverage %.1f, sub/ins/del %.4f/%.4f/%.4f, nsym %d, repair %s\n",
               total / 1048576.0, (unsigned long long)M, L, cfg.coverage, cfg.p_sub, cfg.p_ins, cfg.p_del, cfg.nsym,
               !cfg.repair ? "off" : cfg.repair_dedup ? "dedup" : "naive");
        printf("reads   %lld total: %lld clean, %lld repaired, %lld failed | RS decode attempts %lld\n",
               cnt[0], cnt[1], cnt[2], cnt[3], cnt[4]);
        printf("result  %s | oligos lost %lld (%.4f%%) | bytes wrong %lld | fingerprint %016llx\n",
               verdict, cnt[5], 100.0 * cnt[5] / (double)M, cnt[6], (unsigned long long)fp[1]);
        printf("encode  GC %.3f, longest homopolymer %d (sample of rank 0)\n", gc_samples ? gc_sum / gc_samples : 0, run_max);
#ifdef USE_CUDA
        printf("gpu     %s | setup %.3f s | copy in %.3f s | kernel %.3f s | copy out %.3f s\n",
               gpu_t.device, gpu_t.setup, gpu_t.h2d, gpu_t.kernel, gpu_t.d2h);
#endif
        printf("time    total %.3f s |", tot_max);
        for (int p = 0; p < NPH; p++) printf(" %s %.3f", PH_NAME[p], Tmax[p]);
        printf(" | decode imbalance %.2f | peak RSS %.0f MiB/rank\n", imb, rss_max);

        if (cfg.csv) {
            FILE *probe = fopen(cfg.csv, "r");
            int fresh = (probe == NULL);
            if (probe) fclose(probe);
            FILE *f = fopen(cfg.csv, "a");
            if (!f) { fprintf(stderr, "dnastor: cannot open %s\n", cfg.csv); }
            else {
                if (fresh) {
                    fprintf(f, "label,job_id,host,commit,mode,ranks,threads,schedule,input_mib,oligos,coverage,p_sub,p_ins,p_del,nsym,repair,seed,"
                               "reads,reads_clean,reads_repaired,reads_failed,rs_attempts,oligos_lost,bytes_wrong,votes_disagree,fingerprint_in,fingerprint_out,verdict");
                    for (int p = 0; p < NPH; p++) fprintf(f, ",t_%s_max", PH_NAME[p]);
                    for (int p = 0; p < NPH; p++) fprintf(f, ",t_%s_mean", PH_NAME[p]);
                    fprintf(f, ",t_total,decode_imbalance,peak_rss_mib,repair_mode\n");
                }
                csv_text(f, cfg.label);
                fprintf(f, ",%s,%s,%s,%s,%d,%d,%s,%.3f,%llu,%.3f,%.6f,%.6f,%.6f,%d,%d,%llu,"
                           "%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%016llx,%016llx,%s",
                        job ? job : "", host, GIT_HASH, mode_name(), P, threads, sched,
                        total / 1048576.0, (unsigned long long)M, cfg.coverage, cfg.p_sub, cfg.p_ins, cfg.p_del,
                        cfg.nsym, cfg.repair, (unsigned long long)cfg.seed,
                        cnt[0], cnt[1], cnt[2], cnt[3], cnt[4], cnt[5], cnt[6], cnt[7],
                        (unsigned long long)fp[0], (unsigned long long)fp[1], verdict);
                for (int p = 0; p < NPH; p++) fprintf(f, ",%.6f", Tmax[p]);
                for (int p = 0; p < NPH; p++) fprintf(f, ",%.6f", Tsum[p] / P);
                fprintf(f, ",%.6f,%.4f,%.1f,%s\n", tot_max, imb, rss_max,
                        !cfg.repair ? "off" : cfg.repair_dedup ? "dedup" : "naive");
                fclose(f);
            }
        }
    }
    finish(0);
    return 0;
}
