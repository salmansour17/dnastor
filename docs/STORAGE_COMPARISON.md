# DNA vs tape vs disk: comparison from published sources

Owner: Lama Moucattash. Goes into the report as part of the motivation (about half a page with this
table). The professor asked that this comparison use **published figures only**, never our own
assumptions: every number needs a source and, where possible, a page or table number. Leave a cell
as "not reported" rather than estimating.

## Table (fill in)

| Property | DNA | Magnetic tape (LTO) | Hard disk |
|---|---|---|---|
| Density | about 215 PB per gram reported (Erlich & Zielinski, 2017) | [per cartridge, source] | [per drive, source] |
| Lifespan / durability | [source: e.g. Grass et al., 2015] | [manufacturer rating, source] | [typical service life, source] |
| Energy at rest | none needed (dry storage) [cite a review] | [source] | [source] |
| Write speed / cost | [synthesis cost and throughput, source: e.g. Ceze et al., 2019] | [source] | [source] |
| Read speed / cost | [sequencing, source] | [source] | [source] |
| Random access | possible with PCR primers (Organick et al., 2018) | sequential | yes |
| Technology readiness | research / early commercial [source] | mature | mature |

## Sources to start from

These exist and are the standard references; check each figure against the paper itself.

- Church, G. M., Gao, Y. & Kosuri, S. (2012). Next-generation digital information storage in DNA. *Science*, 337, 1628.
- Goldman, N. et al. (2013). Towards practical, high-capacity, low-maintenance information storage in synthesized DNA. *Nature*, 494, 77 to 80.
- Grass, R. N. et al. (2015). Robust chemical preservation of digital information on DNA in silica with error-correcting codes. *Angewandte Chemie*, 54, 2552 to 2555.
- Erlich, Y. & Zielinski, D. (2017). DNA Fountain enables a robust and efficient storage architecture. *Science*, 355, 950 to 954.
- Organick, L. et al. (2018). Random access in large-scale DNA data storage. *Nature Biotechnology*, 36, 242 to 248.
- Ceze, L., Nivala, J. & Strauss, K. (2019). Molecular digital data storage using DNA. *Nature Reviews Genetics*, 20, 456 to 466.
- Tape and disk: the LTO Program's published generation specifications (lto.org) and a manufacturer data sheet for a current enterprise hard disk. Cite the exact document and its date.

## What to write around the table (3 to 5 sentences)

1. DNA wins on density, lifespan and energy at rest, which is what an archive cares about.
2. It loses badly on write cost and speed (chemical synthesis), which is why it targets cold data
   written once and read rarely.
3. Reading needs sequencing plus heavy decoding. That is the part our project measures, and our
   numbers (core-seconds per MiB) show the computing cost an HPC centre would have to plan for.
