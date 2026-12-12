# dnastor: project plan

Group 4: Salma Alnsour, Sanad Albilleh, Lama Moucattash, Adam Khoury, Issam Arida, Habib Rahhal

Working title: **Hard Drives Made of DNA: a parallel DNA archival storage simulator for HPC**

Key dates (Madrid time):

| Date | What |
|---|---|
| Tue 24 Nov | 10 minute progress presentation (feedback only) |
| Tue 15 Dec, 23:00 | Part 2 final submission: report PDF, code and supporting files, recorded 10 minute video |

---

## 1. What "done" means

The project is finished when another group can clone the repository, run one Slurm script per experiment on SciTech, and get our numbers back within normal run-to-run noise. Every claim in the report points to a CSV file in `results/` and the job log that produced it.

Five properties set this apart from a typical class project:

1. **Verified correctness.** Decoded output is compared byte for byte with the input (SHA-256). The parallel version gives the *same* checksum as the serial version for every rank and thread count.
2. **Deterministic randomness.** Every random event (each sequencing error, each read copy) comes from a counter-based generator seeded by `(seed, global id)`. Results do not depend on how many ranks or threads run, so differences in timing are purely performance.
3. **Statistics, not single runs.** Each configuration runs at least 3 times. We report the median and the spread, plus node names and Slurm job IDs.
4. **Explained performance.** Per-phase timers on every rank give the time breakdown and a load-imbalance ratio. `perf` and Slurm accounting (`sacct`) back up the bottleneck claims.
5. **Literature-based storage comparison.** DNA vs tape vs disk uses published figures only, with citations, as the professor asked.

---

## 2. The application

### 2.1 Pipeline

```
input file
  -> split into fragments (oligos)            [encode]
  -> add Reed-Solomon parity, map bits to ACGT
  -> simulate synthesis + sequencing errors   [channel]
  -> shuffle all reads into one unordered pool
  -> decode each read, repair indels          [decode]
  -> vote per fragment, reassemble file
  -> SHA-256 compare with input               [verify]
```

### 2.2 Data layout of one oligo

| Field | Bytes | Purpose |
|---|---|---|
| Index | 4 | Global fragment number, so reads can be put back in order |
| Payload | 24 | User data |
| RS parity | 12 | Reed-Solomon RS(40,28) over GF(2^8), corrects up to 6 byte errors |
| **Total** | **40** | **= 160 bases** at 2 bits per base |

Before mapping to bases, the 40 bytes are XORed with a fixed pseudo-random mask ("whitening"). This breaks up long runs of the same base (homopolymers), which real synthesis handles badly. We report GC content and the longest homopolymer as encoding-quality metrics.

### 2.3 Channel model (simulated wet lab)

Parameters, all configurable on the command line:

- `coverage`: mean number of read copies per oligo (Poisson distributed, so some oligos get 0 copies, which models dropout)
- `p_sub`, `p_ins`, `p_del`: per-base substitution, insertion and deletion rates
- `seed`

Default values come from the error rates reported for Illumina-style sequencing in the papers we cite. A second, harsher profile represents nanopore-style sequencing. **Lama checks both sets of rates against the literature before the final runs.**

### 2.4 Decoder

1. **Fast path:** a read of exactly 160 bases is un-whitened and RS-decoded. If it succeeds, the index tells us which fragment it belongs to.
2. **Indel repair (the expensive kernel):** a read of 159 or 161 bases has one insertion or deletion. We try every possible repair (each deletion position, or each base at each insertion position, about 160 to 640 attempts) and keep the first one that RS-decodes. Reads with more indels are discarded.
3. **Voting:** all successful reads of the same fragment vote, byte by byte, on the final payload.
4. **Outer code (stretch goal, week 2):** a second RS code across groups of oligos, so whole fragments lost to dropout can be rebuilt. This is how published systems reach full recovery and makes the reliability results much stronger.

Why this is a real HPC workload: the indel-repair step costs hundreds of times more than the fast path, and only 10 to 20% of reads need it. Work per read is very uneven. That makes load balance, scheduling and communication the interesting questions.

---

## 3. Parallel design

### 3.1 MPI (main technology, multi-node)

- **Decomposition:** fragments are split into contiguous blocks, one block per rank.
- **Input:** each rank reads its own byte range of the file.
- **Pool shuffle:** after the channel step, every read is sent to a rank chosen from a hash of its global read ID (`MPI_Alltoallv`). This models the real situation, where a sequencer returns reads in random order. It is also our main communication cost.
- **Return routing:** after decoding, each recovered payload goes to the rank that owns its fragment (second `MPI_Alltoallv`), which votes and writes it.
- **Verify:** SHA-256 per block, combined in rank order on rank 0.

### 3.2 OpenMP (main technology, inside each rank)

- `parallel for` over oligos (encode, channel) and over reads (decode).
- Each thread uses its own counter-based random stream, so results match the serial version.
- The decode loop is where scheduling matters: `static` vs `dynamic` vs `guided` is both a sensitivity experiment and our first optimization.

### 3.3 Hybrid runs

The same binary runs as pure MPI (64 ranks x 1 thread), pure OpenMP (1 rank x N threads) or hybrid (for example 8 ranks x 8 threads). We compare these mixes directly.

### 3.4 Additional technology (outside the main code)

- **Plan A: OpenACC GPU port of the indel-repair kernel.** Each repair attempt is independent, which suits a GPU. We need GPU partition access: **send the coordination email to the professor this week.**
- **Plan B (if no GPU access):** MPI-IO collective read/write compared with the plain per-rank POSIX I/O used in the main code.

A negative result is fine as long as we explain it, for example "the GPU kernel was faster but the CPU to GPU data transfer cancelled the gain".

---

## 4. Experiments

All runs go through `sbatch`. Each job writes one CSV row per run with: job ID, nodes, ranks, threads, dataset size, parameters, per-phase times (min, mean, max over ranks), recovery result, peak memory.

| # | Experiment | What varies | Main question |
|---|---|---|---|
| E1 | Baseline | serial build, 1 core, 3 dataset sizes | How long does each phase take? Which phase dominates? |
| E2 | Strong scaling | 1, 2, 4, 8, 16, 32, 64 cores, fixed dataset | Speedup and efficiency; where does it stop scaling? |
| E3 | Weak scaling | fixed data per rank, 1 to 64 ranks | Does communication grow faster than compute? |
| E4 | One vs two nodes | same core count on 1 and 2 nodes | Cost of going over the network |
| E5 | Hybrid mix | 64x1, 16x4, 8x8, 4x16 | Best ranks x threads split |
| E6 | Sensitivity: error rate | indel and substitution rates | How decode cost and recovery change with noise |
| E7 | Sensitivity: coverage | 1 to 10 copies | Reliability vs cost trade-off |
| E8 | Sensitivity: schedule | OpenMP static, dynamic, guided | Effect of uneven work per read |
| E9 | Optimization before/after | see section 5 | Did the change help, and why? |
| E10 | Additional technology | GPU (or MPI-IO) vs CPU | Is the extra technology worth it? |

Dataset sizes are fixed after the first baseline runs, once we know memory per node. Starting estimate: reads take about 33 bytes of memory per input byte at coverage 5, so a 64 MB input needs about 2 GB of read buffers.

Test data: a synthetic "simulation output" (a smooth 2D float field plus noise, generated by a seeded script), plus one real public scientific file for a final demonstration.

### Profiling

- Our own phase timers (`MPI_Wtime`), reduced to min/mean/max across ranks. **Imbalance = max / mean.**
- `perf stat` (instructions per cycle, cache misses) and `perf record` on the decode kernel.
- `sacct` for peak memory (`MaxRSS`) and elapsed time.
- mpiP or LIKWID if available on SciTech (to check).

---

## 5. Optimization candidates

We need at least one with before/after evidence. Plan for two in case one disappoints.

| Candidate | Expected bottleneck it targets | Hypothesis |
|---|---|---|
| Dynamic OpenMP scheduling | Load imbalance in decode | Lower max/mean ratio, better efficiency at high thread counts |
| 2-bit packing of reads | Memory and Alltoallv volume | 4x less memory and communication, faster shuffle |
| Smarter indel repair (estimate the indel position from where RS starts failing) | Compute in the repair kernel | Fewer attempts per bad read |
| Full 64 KB GF(256) multiply table | Inner loop of RS decode | Fewer instructions per attempt |
| Non-blocking exchange overlapped with decode | Communication time | Hides part of the shuffle cost at high rank counts |

---

## 6. Repository layout

```
dna-hpc/
  src/        C sources: main, encode, rs (Reed-Solomon), channel, decode, timers, sha256
  tests/      unit tests (RS encode/decode round trip, codec, repair) + small end-to-end test
  env/        modules.txt, compiler versions, capture_env.sh
  slurm/      one script per experiment (E1 to E10)
  data/       gen_dataset.py (seeded), small sample input
  scripts/    run collection, CSV merge, plots (Python + matplotlib)
  results/    raw CSVs, job logs, figures
  docs/       PLAN.md, report, EuroHPC plan, slides, literature table
  Makefile    targets: serial, omp, mpi, hybrid, test
  README.md
  REPRODUCE.md
```

Builds: `make serial` (no MPI, no OpenMP) is the baseline; `make hybrid` is the main binary. Compiler flags are written into every results row.

Git: a tag at each milestone (`m2-baseline`, `m3-mpi`, `m4-hybrid`, `m5-optimized`, `final`). Every results row stores the commit hash.

---

## 7. Timeline

| When | Goal | Output |
|---|---|---|
| **Mon 23 Nov (tonight)** | Serial + OpenMP + MPI skeleton compiles and round-trips a small file correctly; first Slurm jobs on SciTech | Baseline numbers, first small scaling run, progress slides |
| Tue 24 Nov | Progress presentation | Feedback notes |
| Wed 25 to Sun 29 Nov | Correctness complete: indel repair, voting, unit tests, serial vs parallel checksum check. MPI shuffle working on 2 nodes | Tag `m3-mpi`; E1 and E2 done |
| Mon 30 Nov to Sun 6 Dec | Hybrid tuning, full experiment campaign, profiling, GPU/OpenACC experiment, outer code if time allows | E3 to E8 and E10 CSVs; bottleneck identified |
| Mon 7 to Fri 11 Dec | Optimization + before/after, final reruns, all figures, literature storage table | E9; figures frozen; tag `m5-optimized` |
| Sat 12 to Sun 13 Dec | Report (5 to 7 pages), EuroHPC plan (1 to 2 pages), README, REPRODUCE | Drafts reviewed by two members each |
| Mon 14 Dec | Record the 10 minute video; a member outside the core coders reproduces the main result from REPRODUCE.md | Video, tag `final` |
| **Tue 15 Dec** | Submit by 23:00 Madrid, after checking every file opens and the video link permissions | Submission |

---

## 8. Suggested split of work

| Member | Main responsibility | Also owns |
|---|---|---|
| Salma | Project lead, integration, final report editor | Progress and final presentation |
| Sanad | Reed-Solomon codec and unit tests | Correctness checks (serial vs parallel) |
| Lama | Channel model and error-rate parameters | Literature comparison: DNA vs tape vs disk |
| Adam | MPI layer: decomposition, shuffle, routing, I/O | EuroHPC scale-up plan |
| Issam | OpenMP, profiling, optimization | Bottleneck analysis section |
| Habib | Slurm scripts, experiment automation, plots | GPU / OpenACC experiment, technology matrix |

Everyone records what they did in `docs/CONTRIBUTIONS.md`; the video must state each member's contribution.

---

## 9. Final deliverables checklist

**Report (5 to 7 pages):** problem and motivation; application architecture; HPC implementation; method (cluster, configurations, repetitions); results with interpreted plots; bottleneck analysis with evidence; optimization before/after; technology matrix; conclusions and limitations.

**Technology matrix (planned):**

| Technology | Tested | In final app | Role |
|---|---|---|---|
| Slurm | Yes | Yes | All runs |
| MPI | Yes | Yes | Multi-node decomposition, read shuffle |
| OpenMP | Yes | Yes | Threads inside each rank |
| OpenACC (GPU) | Planned | To decide | Indel-repair kernel |
| MPI-IO | Plan B | To decide | Parallel I/O comparison |
| perf / sacct | Yes | n/a | Profiling, memory |

**EuroHPC plan (1 to 2 pages):** target a CPU partition such as MareNostrum 5 GPP or LUMI-C (GPU partition if the OpenACC kernel pays off); nodes and hours estimated from our weak scaling results, for example "N nodes x H hours x R runs = node-hours"; a petabyte-scale archive scenario; expected scaling limits (all-to-all shuffle).

**Video (about 10 minutes):** objective, workload and baseline; how it works; experiments; results with graphs; optimization; limitations; each member's contribution.

**Supporting files:** source, Slurm scripts, config, results and figures, README, REPRODUCE.md, repository link with access checked.

---

## 10. Risks

| Risk | Mitigation |
|---|---|
| RS decoder bugs | Unit tests against known codewords before any scaling run |
| Not enough memory per node at large sizes | 2-bit packing optimization; size datasets from E1 memory data |
| Cluster queue busy near the deadline | Finish the experiment campaign by 6 Dec |
| No GPU access | Plan B (MPI-IO) |
| Scaling looks bad | Not a failure: explain it with timers and profiling. Understanding counts more than speed |
