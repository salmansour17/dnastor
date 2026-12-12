/* Unit tests: Reed-Solomon round trip and the oligo codec.
 * Exit code 0 means every test passed.
 */
#include <string.h>
#include "../src/common.h"
#include "../src/rng.h"
#include "../src/rs.h"
#include "../src/codec.h"
#include "../src/channel.h"

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static void test_rs_roundtrip(int nsym, int trials) {
    uint8_t gen[MAX_NSYM + 1], msg[MSG_BYTES], cw[MAX_CW_BYTES], ref[MAX_CW_BYTES];
    int n = MSG_BYTES + nsym, t = nsym / 2;
    rs_generator(nsym, gen);
    rng_t r = rng_stream(1, (uint64_t)nsym, 0);
    int ok_within = 0, detected_beyond = 0, beyond = 0;
    for (int trial = 0; trial < trials; trial++) {
        for (int i = 0; i < MSG_BYTES; i++) msg[i] = (uint8_t)rng_next(&r);
        rs_encode(msg, MSG_BYTES, gen, nsym, cw);
        CHECK(rs_decode(cw, n, nsym) == 0, "clean codeword not accepted (nsym %d)", nsym);
        memcpy(ref, cw, (size_t)n);

        int ne = (int)(rng_next(&r) % (uint64_t)(t + 1));   /* 0..t errors: must correct */
        uint8_t used[MAX_CW_BYTES] = {0};
        for (int e = 0; e < ne; e++) {
            int p; do { p = (int)(rng_next(&r) % (uint64_t)n); } while (used[p]);
            used[p] = 1;
            cw[p] ^= (uint8_t)(1 + rng_next(&r) % 255);
        }
        int got = rs_decode(cw, n, nsym);
        if (got == ne && !memcmp(cw, ref, (size_t)n)) ok_within++;

        memcpy(cw, ref, (size_t)n);                          /* t+1 errors: should usually fail */
        memset(used, 0, sizeof used);
        for (int e = 0; e < t + 1; e++) {
            int p; do { p = (int)(rng_next(&r) % (uint64_t)n); } while (used[p]);
            used[p] = 1;
            cw[p] ^= (uint8_t)(1 + rng_next(&r) % 255);
        }
        beyond++;
        if (rs_decode(cw, n, nsym) < 0) detected_beyond++;
    }
    CHECK(ok_within == trials, "nsym %d: corrected %d of %d words with <= %d errors", nsym, ok_within, trials, t);
    CHECK(detected_beyond > beyond * 9 / 10, "nsym %d: only %d of %d over-limit words flagged", nsym, detected_beyond, beyond);
    printf("rs nsym=%-2d  corrected %d/%d within limit, flagged %d/%d over limit\n", nsym, ok_within, trials, detected_beyond, beyond);
}

static void test_codec(int nsym) {
    codec_init(nsym);
    int L = codec_bases();
    uint8_t payload[PAYLOAD_BYTES], back[PAYLOAD_BYTES], bases[MAX_BASES], read[MAX_READ];
    rng_t r = rng_stream(2, 0, 0);
    int fast = 0, ins = 0, del = 0;
    for (int trial = 0; trial < 300; trial++) {
        for (int i = 0; i < PAYLOAD_BYTES; i++) payload[i] = (uint8_t)rng_next(&r);
        uint32_t idx = (uint32_t)(rng_next(&r) % 100000), got_idx = 0;
        encode_oligo(idx, payload, bases);
        long att = 0;

        /* clean read with a few substitutions */
        memcpy(read, bases, (size_t)L);
        for (int k = 0; k < 3; k++) { int p = (int)(rng_next(&r) % (uint64_t)L); read[p] = (read[p] + 1) & 3; }
        if (decode_read(read, L, 1, 100000, &got_idx, back, &att) == RD_FAST && got_idx == idx && !memcmp(back, payload, PAYLOAD_BYTES)) fast++;

        /* one insertion */
        int p = (int)(rng_next(&r) % (uint64_t)(L + 1));
        memcpy(read, bases, (size_t)p); read[p] = (uint8_t)(rng_next(&r) & 3); memcpy(read + p + 1, bases + p, (size_t)(L - p));
        if (decode_read(read, L + 1, 1, 100000, &got_idx, back, &att) == RD_REPAIRED && got_idx == idx && !memcmp(back, payload, PAYLOAD_BYTES)) ins++;

        /* one deletion */
        p = (int)(rng_next(&r) % (uint64_t)L);
        memcpy(read, bases, (size_t)p); memcpy(read + p, bases + p + 1, (size_t)(L - p - 1));
        if (decode_read(read, L - 1, 1, 100000, &got_idx, back, &att) == RD_REPAIRED && got_idx == idx && !memcmp(back, payload, PAYLOAD_BYTES)) del++;
    }
    CHECK(fast == 300, "codec nsym %d: substitution reads %d/300", nsym, fast);
    CHECK(ins >= 297, "codec nsym %d: insertion repair %d/300", nsym, ins);
    CHECK(del >= 297, "codec nsym %d: deletion repair %d/300", nsym, del);
    printf("codec nsym=%-2d  substitutions %d/300, insertion repair %d/300, deletion repair %d/300\n", nsym, fast, ins, del);
}

static void test_determinism(void) {
    codec_init(12);
    uint8_t bases[MAX_BASES], a[MAX_READ], b[MAX_READ], payload[PAYLOAD_BYTES] = {1, 2, 3};
    encode_oligo(7, payload, bases);
    int la = channel_read(42, 7, 3, bases, codec_bases(), 0.01, 0.01, 0.01, a);
    int lb = channel_read(42, 7, 3, bases, codec_bases(), 0.01, 0.01, 0.01, b);
    CHECK(la == lb && !memcmp(a, b, (size_t)la), "channel is not deterministic");
    printf("channel  deterministic for a fixed (seed, oligo, copy)\n");
}

/* The optimized repair (dedup) must give exactly the same answer as the naive
 * search for every read, with no more decodes. Reads come from the real channel
 * with high indel rates, so many need repair and some cannot be repaired. */
static void test_repair_modes(void) {
    codec_init(12);
    const int L = codec_bases(), N = 3000;
    uint8_t payload[PAYLOAD_BYTES], bases[MAX_BASES], read[MAX_READ];
    uint8_t p_naive[PAYLOAD_BYTES], p_dedup[PAYLOAD_BYTES];
    rng_t r = rng_stream(3, 0, 0);
    long att_naive = 0, att_dedup = 0;
    int same = 0, repaired = 0, failed = 0;
    for (int i = 0; i < N; i++) {
        for (int k = 0; k < PAYLOAD_BYTES; k++) payload[k] = (uint8_t)rng_next(&r);
        encode_oligo((uint32_t)i, payload, bases);
        int len = channel_read(9, (uint64_t)i, 0, bases, L, 0.005, 0.003, 0.003, read);
        uint32_t i_naive = 0, i_dedup = 0;
        codec_set_repair_mode(0);
        int s_naive = decode_read(read, len, 1, N, &i_naive, p_naive, &att_naive);
        codec_set_repair_mode(1);
        int s_dedup = decode_read(read, len, 1, N, &i_dedup, p_dedup, &att_dedup);
        if (s_naive == s_dedup && (s_naive == RD_FAIL ||
            (i_naive == i_dedup && !memcmp(p_naive, p_dedup, PAYLOAD_BYTES)))) same++;
        repaired += (s_naive == RD_REPAIRED);
        failed += (s_naive == RD_FAIL);
    }
    CHECK(same == N, "repair modes disagree on %d of %d reads", N - same, N);
    CHECK(att_dedup <= att_naive, "dedup used more decodes (%ld) than naive (%ld)", att_dedup, att_naive);
    CHECK(repaired > 0, "no read needed repair, so the test proves nothing");
    printf("repair   naive == dedup on %d/%d reads (%d repaired, %d failed); decodes %ld -> %ld (%.1f%% fewer)\n",
           same, N, repaired, failed, att_naive, att_dedup, 100.0 * (att_naive - att_dedup) / (double)att_naive);
}

int main(void) {
    rs_init();
    test_rs_roundtrip(8, 2000);
    test_rs_roundtrip(12, 2000);
    test_rs_roundtrip(16, 2000);
    test_codec(12);
    test_codec(8);
    test_determinism();
    test_repair_modes();
    printf(failures ? "\n%d test(s) FAILED\n" : "\nall tests passed\n", failures);
    return failures ? 1 : 0;
}
