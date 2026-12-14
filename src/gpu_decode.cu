/* CUDA port of the decode step (experiment E13).
 *
 * One GPU thread decodes one read: bases to bytes, un-whitening, Reed-Solomon
 * decoding with the 256 x 256 product table, and, for reads one base too long or
 * too short, the dedup repair search. It is a line-by-line port of try_decode,
 * decode_read (codec.c) and rs_decode (rs.c), so the results are identical to
 * the CPU builds; the end-to-end comparison in E13 checks this.
 *
 * Threads of a warp run in lockstep, but reads differ a lot in cost (one decode
 * for a clean read, up to 640 for a damaged one), so warps diverge. Measuring
 * how much that costs is the point of the experiment.
 */
#include <cuda_runtime.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "common.h"
#include "gpu.h"

#define CK(call) do {                                                              \
        cudaError_t e_ = (call);                                                   \
        if (e_ != cudaSuccess) {                                                   \
            fprintf(stderr, "dnastor: CUDA error \"%s\" at %s:%d\n",               \
                    cudaGetErrorString(e_), __FILE__, __LINE__);                   \
            exit(3);                                                               \
        }                                                                          \
    } while (0)

#define FRAG_BYTES (4 + PAYLOAD_BYTES)   /* same layout as frag_t in main.c */

__device__ uint8_t d_exp[512];
__device__ uint8_t d_log[256];
__device__ uint8_t d_mul[256][256];
__constant__ uint8_t c_mask[MAX_CW_BYTES];

/* ---- Galois field GF(2^8), primitive polynomial 0x11d (as rs.c) ---- */
__device__ __forceinline__ uint8_t gmul(uint8_t a, uint8_t b) { return d_mul[a][b]; }

__device__ __forceinline__ uint8_t gdiv(uint8_t a, uint8_t b) {
    if (!a) return 0;
    return d_exp[d_log[a] + 255 - d_log[b]];
}

__device__ __forceinline__ uint8_t galpha(int e) {
    e %= 255;
    if (e < 0) e += 255;
    return d_exp[e];
}

__device__ __forceinline__ uint8_t eval_hi(const uint8_t *p, int n, uint8_t x) {
    const uint8_t *mx = d_mul[x];
    uint8_t y = p[0];
    for (int i = 1; i < n; i++) y = mx[y] ^ p[i];
    return y;
}

__device__ __forceinline__ uint8_t eval_lo(const uint8_t *p, int deg, uint8_t x) {
    const uint8_t *mx = d_mul[x];
    uint8_t y = p[deg];
    for (int i = deg - 1; i >= 0; i--) y = mx[y] ^ p[i];
    return y;
}

__device__ int d_syndromes(const uint8_t *cw, int n, int nsym, uint8_t *s) {
    int nonzero = 0;
    for (int j = 0; j < nsym; j++) {
        s[j] = eval_hi(cw, n, galpha(j));
        nonzero |= s[j];
    }
    return nonzero;
}

/* rs_decode from rs.c */
__device__ int d_rs_decode(uint8_t *cw, int n, int nsym) {
    uint8_t S[MAX_NSYM];
    if (!d_syndromes(cw, n, nsym, S)) return 0;

    uint8_t C[2 * MAX_NSYM + 2], B[2 * MAX_NSYM + 2], T[2 * MAX_NSYM + 2];
    for (int i = 0; i < 2 * MAX_NSYM + 2; i++) { C[i] = 0; B[i] = 0; }
    C[0] = 1; B[0] = 1;
    int L = 0, m = 1;
    uint8_t b = 1;
    for (int r = 0; r < nsym; r++) {
        uint8_t d = S[r];
        for (int i = 1; i <= L; i++) d ^= gmul(C[i], S[r - i]);
        if (d == 0) { m++; continue; }
        uint8_t coef = gdiv(d, b);
        if (2 * L <= r) {
            for (int i = 0; i < 2 * MAX_NSYM + 2; i++) T[i] = C[i];
            for (int i = 0; i + m <= nsym; i++) C[i + m] ^= gmul(coef, B[i]);
            L = r + 1 - L;
            for (int i = 0; i < 2 * MAX_NSYM + 2; i++) B[i] = T[i];
            b = d;
            m = 1;
        } else {
            for (int i = 0; i + m <= nsym; i++) C[i + m] ^= gmul(coef, B[i]);
            m++;
        }
    }
    if (2 * L > nsym) return -1;

    int pos[MAX_NSYM];
    int cnt = 0;
    for (int p = 0; p < n; p++) {
        if (eval_lo(C, L, galpha(-p)) == 0) {
            if (cnt == L) return -1;
            pos[cnt++] = p;
        }
    }
    if (cnt != L) return -1;

    uint8_t Om[MAX_NSYM];
    for (int i = 0; i < nsym; i++) {
        uint8_t v = 0;
        for (int j = 0; j <= i; j++) {
            if (i - j <= L) v ^= gmul(S[j], C[i - j]);
        }
        Om[i] = v;
    }

    for (int k = 0; k < cnt; k++) {
        uint8_t X = galpha(pos[k]);
        uint8_t Xinv = galpha(-pos[k]);
        uint8_t num = eval_lo(Om, nsym - 1, Xinv);
        uint8_t den = 0, xp = 1;
        uint8_t x2 = gmul(Xinv, Xinv);
        for (int i = 1; i <= L; i += 2) {
            den ^= gmul(C[i], xp);
            xp = gmul(xp, x2);
        }
        if (!den) return -1;
        cw[n - 1 - pos[k]] ^= gmul(X, gdiv(num, den));
    }

    if (d_syndromes(cw, n, nsym, S)) return -1;
    return L;
}

/* try_decode from codec.c: a read of exactly 4 * n bases */
__device__ int d_try_decode(const uint8_t *b, int n, int nsym, uint64_t n_oligos,
                            uint32_t *index, uint8_t *payload) {
    uint8_t cw[MAX_CW_BYTES];
    for (int i = 0; i < n; i++) {
        uint8_t v = (uint8_t)((b[4 * i] << 6) | (b[4 * i + 1] << 4) | (b[4 * i + 2] << 2) | b[4 * i + 3]);
        cw[i] = v ^ c_mask[i];
    }
    if (d_rs_decode(cw, n, nsym) < 0) return 0;
    uint32_t idx = ((uint32_t)cw[0] << 24) | ((uint32_t)cw[1] << 16) | ((uint32_t)cw[2] << 8) | cw[3];
    if ((uint64_t)idx >= n_oligos) return 0;
    *index = idx;
    for (int i = 0; i < PAYLOAD_BYTES; i++) payload[i] = cw[INDEX_BYTES + i];
    return 1;
}

/* decode_read from codec.c */
__device__ int d_decode_read(const uint8_t *bases, int len, int repair, int dedup, int n, int nsym,
                             uint64_t n_oligos, uint32_t *index, uint8_t *payload, int *attempts) {
    const int L = 4 * n;
    if (len == L) {
        (*attempts)++;
        return d_try_decode(bases, n, nsym, n_oligos, index, payload) ? RD_FAST : RD_FAIL;
    }
    if (!repair) return RD_FAIL;

    uint8_t tmp[MAX_READ];
    if (len == L + 1) {
        for (int p = 0; p <= L; p++) {
            if (dedup && p > 0 && bases[p] == bases[p - 1]) continue;
            for (int i = 0; i < p; i++) tmp[i] = bases[i];
            for (int i = p; i < L; i++) tmp[i] = bases[i + 1];
            (*attempts)++;
            if (d_try_decode(tmp, n, nsym, n_oligos, index, payload)) return RD_REPAIRED;
        }
    } else if (len == L - 1) {
        for (int p = 0; p <= len; p++) {
            for (int i = 0; i < p; i++) tmp[i] = bases[i];
            for (int i = p; i < len; i++) tmp[i + 1] = bases[i];
            for (uint8_t b = 0; b < 4; b++) {
                if (dedup && p > 0 && bases[p - 1] == b) continue;
                tmp[p] = b;
                (*attempts)++;
                if (d_try_decode(tmp, n, nsym, n_oligos, index, payload)) return RD_REPAIRED;
            }
        }
    }
    return RD_FAIL;
}

__global__ void decode_kernel(const uint8_t *reads, size_t nreads, size_t rec, int repair, int dedup,
                              int n, int nsym, uint64_t n_oligos,
                              uint8_t *frags, uint8_t *status, int *attempts) {
    size_t r = (size_t)blockIdx.x * blockDim.x + threadIdx.x;
    if (r >= nreads) return;
    const uint8_t *p = reads + r * rec;
    int len = p[0] | (p[1] << 8);                       /* uint16, little endian as written on the host */
    uint32_t idx = 0;
    uint8_t payload[PAYLOAD_BYTES];
    int att = 0;
    int st = d_decode_read(p + 2, len, repair, dedup, n, nsym, n_oligos, &idx, payload, &att);
    uint8_t *f = frags + r * FRAG_BYTES;
    f[0] = (uint8_t)idx; f[1] = (uint8_t)(idx >> 8); f[2] = (uint8_t)(idx >> 16); f[3] = (uint8_t)(idx >> 24);
    for (int i = 0; i < PAYLOAD_BYTES; i++) f[4 + i] = payload[i];
    status[r] = (uint8_t)st;
    attempts[r] = att;
}

static double seconds_since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

extern "C" long long gpu_decode_reads(const uint8_t *reads, size_t nreads, size_t rec, int repair, int dedup,
                                      uint64_t n_oligos, int nsym, const uint8_t *mask,
                                      void *frags, uint8_t *status, gpu_times_t *t) {
    static int ready = 0;
    memset(t, 0, sizeof *t);
    auto t0 = std::chrono::steady_clock::now();
    if (!ready) {
        /* the same tables as rs_init() */
        uint8_t ex[512], lg[256];
        static uint8_t mul[256][256];
        int x = 1;
        for (int i = 0; i < 255; i++) {
            ex[i] = (uint8_t)x;
            lg[x] = (uint8_t)i;
            x <<= 1;
            if (x & 0x100) x ^= 0x11d;
        }
        for (int i = 255; i < 512; i++) ex[i] = ex[i - 255];
        lg[0] = 0;
        for (int a = 0; a < 256; a++)
            for (int b = 0; b < 256; b++)
                mul[a][b] = (a && b) ? ex[lg[a] + lg[b]] : 0;
        CK(cudaFree(0));                                  /* create the CUDA context */
        CK(cudaDeviceSetLimit(cudaLimitStackSize, 4096)); /* per-thread arrays of the decoder */
        CK(cudaMemcpyToSymbol(d_exp, ex, sizeof ex));
        CK(cudaMemcpyToSymbol(d_log, lg, sizeof lg));
        CK(cudaMemcpyToSymbol(d_mul, mul, sizeof mul));
        CK(cudaMemcpyToSymbol(c_mask, mask, MAX_CW_BYTES));
        ready = 1;
    }
    cudaDeviceProp prop;
    CK(cudaGetDeviceProperties(&prop, 0));
    snprintf(t->device, sizeof t->device, "%.127s", prop.name);
    t->setup = seconds_since(t0);

    const int n = MSG_BYTES + nsym;
    uint8_t *d_reads = NULL, *d_frags = NULL, *d_status = NULL;
    int *d_att = NULL;
    size_t nr = nreads ? nreads : 1;
    CK(cudaMalloc(&d_reads, nr * rec));
    CK(cudaMalloc(&d_frags, nr * FRAG_BYTES));
    CK(cudaMalloc(&d_status, nr));
    CK(cudaMalloc(&d_att, nr * sizeof(int)));

    t0 = std::chrono::steady_clock::now();
    if (nreads) CK(cudaMemcpy(d_reads, reads, nreads * rec, cudaMemcpyHostToDevice));
    t->h2d = seconds_since(t0);

    t0 = std::chrono::steady_clock::now();
    if (nreads) {
        const int threads = 128;
        const unsigned blocks = (unsigned)((nreads + threads - 1) / threads);
        decode_kernel<<<blocks, threads>>>(d_reads, nreads, rec, repair, dedup, n, nsym, n_oligos,
                                           d_frags, d_status, d_att);
        CK(cudaGetLastError());
        CK(cudaDeviceSynchronize());
    }
    t->kernel = seconds_since(t0);

    int *att = (int *)xmalloc(nr * sizeof(int));
    t0 = std::chrono::steady_clock::now();
    if (nreads) {
        CK(cudaMemcpy(frags, d_frags, nreads * FRAG_BYTES, cudaMemcpyDeviceToHost));
        CK(cudaMemcpy(status, d_status, nreads, cudaMemcpyDeviceToHost));
        CK(cudaMemcpy(att, d_att, nreads * sizeof(int), cudaMemcpyDeviceToHost));
    }
    t->d2h = seconds_since(t0);

    long long total = 0;
    for (size_t r = 0; r < nreads; r++) total += att[r];
    free(att);
    CK(cudaFree(d_reads)); CK(cudaFree(d_frags)); CK(cudaFree(d_status)); CK(cudaFree(d_att));
    return total;
}
