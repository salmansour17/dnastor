/* Oligo codec: bytes <-> bases, whitening, and per-read decoding with
 * single insertion / deletion repair.
 *
 * Bases are stored one per byte as 0..3 (A, C, G, T).
 */
#ifndef DNASTOR_CODEC_H
#define DNASTOR_CODEC_H

#include <stdint.h>

void codec_init(int nsym);

/* Indel repair search: 0 = naive (every candidate), 1 = skip candidates that
 * give the same read as one already tried (default). Same results, fewer decodes. */
void codec_set_repair_mode(int dedup);
int  codec_cw_bytes(void);   /* codeword length n = MSG_BYTES + nsym */
int  codec_bases(void);      /* oligo length in bases = 4 * n */
const uint8_t *codec_mask(void);   /* whitening mask (MAX_CW_BYTES), for the GPU decoder */

/* Build the oligo for one fragment. out must hold codec_bases() bytes. */
void encode_oligo(uint32_t index, const uint8_t *payload, uint8_t *out);

/* Decode one read. Returns RD_FAST, RD_REPAIRED or RD_FAIL.
 * On success fills *index and payload (PAYLOAD_BYTES).
 * *attempts counts RS decode calls (cost metric). */
int decode_read(const uint8_t *bases, int len, int repair, uint64_t n_oligos,
                uint32_t *index, uint8_t *payload, long *attempts);

/* Encoding quality of one oligo: GC fraction and longest homopolymer run. */
void oligo_stats(const uint8_t *bases, int len, double *gc, int *max_run);

#endif
