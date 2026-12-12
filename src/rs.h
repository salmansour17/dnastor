/* Reed-Solomon code over GF(2^8), primitive polynomial 0x11d, generator roots
 * alpha^0 .. alpha^(nsym-1). Byte i of a codeword of length n is the
 * coefficient of x^(n-1-i). Corrects up to nsym/2 byte errors.
 */
#ifndef DNASTOR_RS_H
#define DNASTOR_RS_H

#include <stdint.h>

void rs_init(void);

/* Generator polynomial for nsym parity bytes (gen has nsym+1 entries, gen[0] = 1). */
void rs_generator(int nsym, uint8_t *gen);

/* Systematic encode: cw[0..k-1] = msg, cw[k..k+nsym-1] = parity. */
void rs_encode(const uint8_t *msg, int k, const uint8_t *gen, int nsym, uint8_t *cw);

/* Decode in place. Returns the number of corrected bytes (0..nsym/2),
 * or -1 if the word cannot be decoded. */
int rs_decode(uint8_t *cw, int n, int nsym);

#endif
