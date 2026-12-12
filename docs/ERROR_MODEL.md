# The simulated DNA channel and its parameters

Owner: Lama Moucattash. Source for the report's "Application architecture" section (error model part).

## What the channel does (src/channel.c)

1. **Copies.** Each fragment gets a Poisson-distributed number of read copies with mean `--coverage`
   (default 10). Zero copies means the fragment is lost (**dropout**), which happens with probability
   e^-coverage: about 0.0045% of fragments at coverage 10. The first SciTech runs lost 10 of 349,526
   fragments at 8 MiB, close to the 15.9 that probability predicts.
2. **Errors per base.** Each base of each copy is independently:
   - deleted with probability `--p-del` (default 0.0005),
   - preceded by a random inserted base with probability `--p-ins` (default 0.0005),
   - replaced by one of the other three bases with probability `--p-sub` (default 0.005),
   - otherwise copied unchanged.
3. **Order.** The reads are shuffled across MPI ranks, as a sequencer returns them in no order.

Every random draw comes from a stream keyed by (seed, fragment, copy), so the same seed gives the same
reads whatever the number of ranks or threads.

## Are the defaults realistic? (fill in)

Compare our defaults with measured rates for synthesis plus Illumina sequencing, and for nanopore
sequencing. A good source that measures the whole DNA storage channel:

- Heckel, R., Mikutis, G. & Grass, R. N. (2019). A characterization of the DNA data storage channel.
  *Scientific Reports*, 9, 9663.

| Error type | Our default | Illumina-based channel [source] | Nanopore [source] |
|---|---|---|---|
| Substitution per base | 0.5% | [ ] | [ ] |
| Insertion per base | 0.05% | [ ] | [ ] |
| Deletion per base | 0.05% | [ ] | [ ] |
| Dropout / coverage spread | Poisson, mean 10 | [ ] | [ ] |

Then one or two sentences: are our defaults inside the published range, and how does experiment E6
(higher indel and substitution rates) relate to the nanopore case?

## Simplifications to state in the report

- Errors are independent per base; real errors cluster (for example after long runs of one letter).
- Copy numbers are Poisson; real PCR gives a wider spread, so real dropout can be higher.
- Reads with two or more insertions or deletions are discarded, not repaired.
- No primers: real pools add primer sites for random access (Organick et al., 2018).
