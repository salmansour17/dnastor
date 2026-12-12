#include <math.h>
#include <string.h>
#include "dataset.h"
#include "rng.h"

#define FIELD_NX 4096u

static float field_value(uint64_t seed, uint64_t f) {
    float x = (float)(f % FIELD_NX), y = (float)(f / FIELD_NX);
    rng_t r = rng_stream(seed, f, 7);
    return sinf(0.011f * x) * cosf(0.017f * y)
         + 0.25f * sinf(0.003f * (x + y))
         + 0.02f * ((float)rng_uniform(&r) - 0.5f);
}

void synth_fill(uint64_t seed, uint64_t byte_off, size_t nbytes, uint8_t *out) {
    uint64_t end = byte_off + nbytes;
    for (uint64_t f = byte_off / 4; f * 4 < end; f++) {
        float v = field_value(seed, f);
        uint8_t b[4];
        memcpy(b, &v, 4);
        for (int k = 0; k < 4; k++) {
            uint64_t q = f * 4 + (uint64_t)k;
            if (q >= byte_off && q < end) out[q - byte_off] = b[k];
        }
    }
}
