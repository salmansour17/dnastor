/* gen_field: write the synthetic float32 field to a file, so file-based runs
 * use exactly the same data as --synthetic-mb runs.
 *   usage: gen_field OUTPUT MiB [SEED]
 */
#include <stdio.h>
#include <stdlib.h>
#include "dataset.h"

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: gen_field OUTPUT MiB [SEED]\n"); return 1; }
    unsigned long long total = (unsigned long long)(atof(argv[2]) * 1048576.0);
    unsigned long long seed = argc > 3 ? strtoull(argv[3], NULL, 10) : 42ULL;
    FILE *f = fopen(argv[1], "wb");
    if (!f) { perror(argv[1]); return 1; }
    static unsigned char buf[1 << 20];
    for (unsigned long long off = 0; off < total; off += sizeof buf) {
        size_t n = (size_t)((total - off) < sizeof buf ? (total - off) : sizeof buf);
        synth_fill(seed, off, n, buf);
        if (fwrite(buf, 1, n, f) != n) { perror("write"); return 1; }
    }
    fclose(f);
    printf("wrote %llu bytes to %s (seed %llu)\n", total, argv[1], seed);
    return 0;
}
