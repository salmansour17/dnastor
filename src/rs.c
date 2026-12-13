/* Reed-Solomon over GF(2^8). See rs.h for conventions.
 *
 * Decoder: syndromes -> Berlekamp-Massey (error locator) -> Chien search
 * (error positions) -> Forney (error values) -> syndrome re-check.
 * Polynomials inside the decoder are stored lowest degree first.
 *
 * Field multiplication (96% of the run is in rs_decode, nearly all of it
 * multiplications) uses a full 256 x 256 product table: one load, no branches.
 * Build with -DGF_LOGEXP for the earlier log/exp version (two zero tests, three
 * loads and an add per product); both give exactly the same results, which is
 * how experiment E12 measures this optimization.
 */
#include <string.h>
#include "rs.h"
#include "common.h"

static uint8_t gf_exp[512];
static uint8_t gf_log[256];
#ifndef GF_LOGEXP
static uint8_t gf_mul_tab[256][256];      /* gf_mul_tab[a][b] = a * b in GF(2^8), 64 KB */
#endif

void rs_init(void) {
    int x = 1;
    for (int i = 0; i < 255; i++) {
        gf_exp[i] = (uint8_t)x;
        gf_log[x] = (uint8_t)i;
        x <<= 1;
        if (x & 0x100) x ^= 0x11d;
    }
    for (int i = 255; i < 512; i++) gf_exp[i] = gf_exp[i - 255];
    gf_log[0] = 0; /* never used: mul/div test for zero first */
#ifndef GF_LOGEXP
    for (int a = 0; a < 256; a++)
        for (int b = 0; b < 256; b++)
            gf_mul_tab[a][b] = (a && b) ? gf_exp[gf_log[a] + gf_log[b]] : 0;
#endif
}

#ifdef GF_LOGEXP
static inline uint8_t gf_mul(uint8_t a, uint8_t b) {
    if (!a || !b) return 0;
    return gf_exp[gf_log[a] + gf_log[b]];
}
#else
static inline uint8_t gf_mul(uint8_t a, uint8_t b) { return gf_mul_tab[a][b]; }
#endif

static inline uint8_t gf_div(uint8_t a, uint8_t b) {
    if (!a) return 0;
    return gf_exp[gf_log[a] + 255 - gf_log[b]];
}

/* alpha^e for any integer e (may be negative) */
static inline uint8_t gf_alpha(int e) {
    e %= 255;
    if (e < 0) e += 255;
    return gf_exp[e];
}

void rs_generator(int nsym, uint8_t *gen) {
    /* gen is highest degree first; multiply by (x + alpha^j) for j = 0..nsym-1 */
    uint8_t tmp[MAX_NSYM + 1];
    int len = 1;
    gen[0] = 1;
    for (int j = 0; j < nsym; j++) {
        uint8_t a = gf_alpha(j);
        tmp[0] = gen[0];
        for (int i = 1; i < len; i++) tmp[i] = gen[i] ^ gf_mul(gen[i - 1], a);
        tmp[len] = gf_mul(gen[len - 1], a);
        len++;
        memcpy(gen, tmp, (size_t)len);
    }
}

void rs_encode(const uint8_t *msg, int k, const uint8_t *gen, int nsym, uint8_t *cw) {
    memcpy(cw, msg, (size_t)k);
    memset(cw + k, 0, (size_t)nsym);
    for (int i = 0; i < k; i++) {
        uint8_t coef = cw[i];
        if (!coef) continue;
        for (int j = 1; j <= nsym; j++) cw[i + j] ^= gf_mul(gen[j], coef);
    }
    memcpy(cw, msg, (size_t)k); /* the division overwrote the message part */
}

/* Evaluate a highest-degree-first polynomial (the codeword) at x. With the
 * product table, multiplying by the fixed x is a look-up in one 256-byte row. */
static inline uint8_t eval_hi(const uint8_t *p, int n, uint8_t x) {
    uint8_t y = p[0];
#ifdef GF_LOGEXP
    for (int i = 1; i < n; i++) y = gf_mul(y, x) ^ p[i];
#else
    const uint8_t *mx = gf_mul_tab[x];
    for (int i = 1; i < n; i++) y = mx[y] ^ p[i];
#endif
    return y;
}

/* Evaluate a lowest-degree-first polynomial of degree deg at x. */
static inline uint8_t eval_lo(const uint8_t *p, int deg, uint8_t x) {
    uint8_t y = p[deg];
#ifdef GF_LOGEXP
    for (int i = deg - 1; i >= 0; i--) y = gf_mul(y, x) ^ p[i];
#else
    const uint8_t *mx = gf_mul_tab[x];
    for (int i = deg - 1; i >= 0; i--) y = mx[y] ^ p[i];
#endif
    return y;
}

static int syndromes(const uint8_t *cw, int n, int nsym, uint8_t *s) {
    int nonzero = 0;
    for (int j = 0; j < nsym; j++) {
        s[j] = eval_hi(cw, n, gf_alpha(j));
        nonzero |= s[j];
    }
    return nonzero;
}

int rs_decode(uint8_t *cw, int n, int nsym) {
    uint8_t S[MAX_NSYM];
    if (!syndromes(cw, n, nsym, S)) return 0;

    /* Berlekamp-Massey */
    uint8_t C[2 * MAX_NSYM + 2] = {0}, B[2 * MAX_NSYM + 2] = {0}, T[2 * MAX_NSYM + 2];
    C[0] = 1; B[0] = 1;
    int L = 0, m = 1;
    uint8_t b = 1;
    for (int r = 0; r < nsym; r++) {
        uint8_t d = S[r];
        for (int i = 1; i <= L; i++) d ^= gf_mul(C[i], S[r - i]);
        if (d == 0) { m++; continue; }
        uint8_t coef = gf_div(d, b);
        if (2 * L <= r) {
            memcpy(T, C, sizeof C);
            for (int i = 0; i + m <= nsym; i++) C[i + m] ^= gf_mul(coef, B[i]);
            L = r + 1 - L;
            memcpy(B, T, sizeof B);
            b = d;
            m = 1;
        } else {
            for (int i = 0; i + m <= nsym; i++) C[i + m] ^= gf_mul(coef, B[i]);
            m++;
        }
    }
    if (2 * L > nsym) return -1;

    /* Chien search: an error at power p (byte n-1-p) <=> Lambda(alpha^-p) == 0 */
    int pos[MAX_NSYM];
    int cnt = 0;
    for (int p = 0; p < n; p++) {
        if (eval_lo(C, L, gf_alpha(-p)) == 0) {
            if (cnt == L) return -1;
            pos[cnt++] = p;
        }
    }
    if (cnt != L) return -1;

    /* Error evaluator Omega = S * Lambda mod x^nsym */
    uint8_t Om[MAX_NSYM];
    for (int i = 0; i < nsym; i++) {
        uint8_t v = 0;
        for (int j = 0; j <= i; j++) {
            if (i - j <= L) v ^= gf_mul(S[j], C[i - j]);
        }
        Om[i] = v;
    }

    /* Forney (first consecutive root alpha^0): e = X * Omega(X^-1) / Lambda'(X^-1) */
    for (int k = 0; k < cnt; k++) {
        uint8_t X = gf_alpha(pos[k]);
        uint8_t Xinv = gf_alpha(-pos[k]);
        uint8_t num = eval_lo(Om, nsym - 1, Xinv);
        uint8_t den = 0, xp = 1;               /* xp = Xinv^(i-1) for odd i */
        uint8_t x2 = gf_mul(Xinv, Xinv);
        for (int i = 1; i <= L; i += 2) {
            den ^= gf_mul(C[i], xp);
            xp = gf_mul(xp, x2);
        }
        if (!den) return -1;
        cw[n - 1 - pos[k]] ^= gf_mul(X, gf_div(num, den));
    }

    if (syndromes(cw, n, nsym, S)) return -1;  /* safety: must be a codeword now */
    return L;
}
