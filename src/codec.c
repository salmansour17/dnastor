#include <string.h>
#include "common.h"
#include "codec.h"
#include "rng.h"
#include "rs.h"

static int     g_nsym;
static int     g_n;                  /* codeword bytes */
static int     g_L;                  /* oligo bases */
static uint8_t g_gen[MAX_NSYM + 1];
static uint8_t g_mask[MAX_CW_BYTES];  /* whitening mask, fixed for every oligo */
static int     g_dedup = 1;           /* indel repair skips duplicate candidates */

void codec_set_repair_mode(int dedup) { g_dedup = dedup ? 1 : 0; }

void codec_init(int nsym) {
    g_nsym = nsym;
    g_n = MSG_BYTES + nsym;
    g_L = 4 * g_n;
    rs_generator(nsym, g_gen);
    rng_t r = rng_stream(0x444E4153544F52ULL, 0, 0);   /* fixed key, independent of --seed */
    for (int i = 0; i < MAX_CW_BYTES; i++) g_mask[i] = (uint8_t)(rng_next(&r) & 0xFF);
}

int codec_cw_bytes(void) { return g_n; }
int codec_bases(void)    { return g_L; }
const uint8_t *codec_mask(void) { return g_mask; }

void encode_oligo(uint32_t index, const uint8_t *payload, uint8_t *out) {
    uint8_t msg[MSG_BYTES], cw[MAX_CW_BYTES];
    msg[0] = (uint8_t)(index >> 24);
    msg[1] = (uint8_t)(index >> 16);
    msg[2] = (uint8_t)(index >> 8);
    msg[3] = (uint8_t)index;
    memcpy(msg + INDEX_BYTES, payload, PAYLOAD_BYTES);
    rs_encode(msg, MSG_BYTES, g_gen, g_nsym, cw);
    for (int i = 0; i < g_n; i++) {
        uint8_t v = cw[i] ^ g_mask[i];
        out[4 * i + 0] = (v >> 6) & 3;
        out[4 * i + 1] = (v >> 4) & 3;
        out[4 * i + 2] = (v >> 2) & 3;
        out[4 * i + 3] = v & 3;
    }
}

/* Decode a read of exactly g_L bases. */
static int try_decode(const uint8_t *b, uint64_t n_oligos, uint32_t *index, uint8_t *payload) {
    uint8_t cw[MAX_CW_BYTES];
    for (int i = 0; i < g_n; i++) {
        uint8_t v = (uint8_t)((b[4 * i] << 6) | (b[4 * i + 1] << 4) | (b[4 * i + 2] << 2) | b[4 * i + 3]);
        cw[i] = v ^ g_mask[i];
    }
    if (rs_decode(cw, g_n, g_nsym) < 0) return 0;
    uint32_t idx = ((uint32_t)cw[0] << 24) | ((uint32_t)cw[1] << 16) | ((uint32_t)cw[2] << 8) | cw[3];
    if ((uint64_t)idx >= n_oligos) return 0;      /* decoded to a fragment that cannot exist */
    *index = idx;
    memcpy(payload, cw + INDEX_BYTES, PAYLOAD_BYTES);
    return 1;
}

int decode_read(const uint8_t *bases, int len, int repair, uint64_t n_oligos,
                uint32_t *index, uint8_t *payload, long *attempts) {
    if (len == g_L) {
        (*attempts)++;
        return try_decode(bases, n_oligos, index, payload) ? RD_FAST : RD_FAIL;
    }
    if (!repair) return RD_FAIL;

    /* With g_dedup, candidates identical to one already tried are skipped. A
     * skipped candidate is the same sequence as an earlier one, which failed,
     * so the result is exactly the same as the naive search, with fewer decodes. */
    uint8_t tmp[MAX_READ];
    if (len == g_L + 1) {
        /* one insertion: try deleting each base */
        for (int p = 0; p <= g_L; p++) {
            /* deleting either of two equal neighbours gives the same read */
            if (g_dedup && p > 0 && bases[p] == bases[p - 1]) continue;
            memcpy(tmp, bases, (size_t)p);
            memcpy(tmp + p, bases + p + 1, (size_t)(g_L - p));
            (*attempts)++;
            if (try_decode(tmp, n_oligos, index, payload)) return RD_REPAIRED;
        }
    } else if (len == g_L - 1) {
        /* one deletion: try inserting each base at each position */
        for (int p = 0; p <= len; p++) {
            memcpy(tmp, bases, (size_t)p);
            memcpy(tmp + p + 1, bases + p, (size_t)(len - p));
            for (uint8_t b = 0; b < 4; b++) {
                /* inserting b just after an equal base gives the same read as inserting it before */
                if (g_dedup && p > 0 && bases[p - 1] == b) continue;
                tmp[p] = b;
                (*attempts)++;
                if (try_decode(tmp, n_oligos, index, payload)) return RD_REPAIRED;
            }
        }
    }
    return RD_FAIL;
}

void oligo_stats(const uint8_t *bases, int len, double *gc, int *max_run) {
    int g = 0, run = 1, best = 1;
    for (int i = 0; i < len; i++) {
        if (bases[i] == 1 || bases[i] == 2) g++;
        if (i > 0) {
            run = (bases[i] == bases[i - 1]) ? run + 1 : 1;
            if (run > best) best = run;
        }
    }
    *gc = len ? (double)g / len : 0.0;
    *max_run = best;
}
