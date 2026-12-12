# Final report outline (5 to 7 pages, figures included)

Editor: Salma Alnsour. Each owner drafts their section in a shared document; Salma merges, checks
every number against `results/final/summary.md` and the CSVs, and cuts to 7 pages.

| # | Section | Owner | Length | Material |
|---|---|---|---|---|
| 1 | Problem and motivation | Salma, Lama | 0.5 p | Why DNA archives; why decoding needs HPC; `docs/STORAGE_COMPARISON.md` table |
| 2 | Application architecture | Salma, Lama, Sanad | 1 p | Pipeline figure; oligo layout (4 + 24 + 12 bytes, 160 bases); Reed-Solomon decoder; indel repair; `docs/ERROR_MODEL.md` |
| 3 | HPC implementation | Adam, Issam | 0.75 p | MPI decomposition and the two all-to-all exchanges; OpenMP loops and `schedule(runtime)`; counter-based random streams (identical results for any ranks or threads); MPI-IO |
| 4 | Experimental methodology | Habib | 0.5 p | SciTech nodes (AMD EPYC, 2 × 128 cores, 2 hardware threads per core: Slurm counts threads as CPUs); GCC 12.3.0, OpenMPI 4.1.5, flags; synthetic dataset and defaults; 3 repetitions, medians; E1 to E11 list |
| 5 | Results | Habib, Adam | 1.5 p | E1 baseline; E2 and E2b strong scaling (speedup and efficiency per physical core); E3 weak scaling; E4 one vs two nodes; E5 ranks × threads; E6/E7 sensitivity. **Interpret each figure in 2 or 3 sentences** |
| 6 | Bottleneck analysis | Issam | 0.75 p | Decode is about 99% of the time; repair reads are about 14% of reads but about 96% of decodes; E8 schedule result; E11 gprof/perf evidence; remaining serial vote step; exchange share at scale |
| 7 | Optimization | Issam, Sanad | 0.5 p | Dedup repair search: why candidates repeat, why the result is identical (tests), E9 before/after (decodes, time, same fingerprint) |
| 8 | Technology exploration | Habib, Adam | 0.5 p | `docs/TECHNOLOGY_MATRIX.md`; E10 MPI-IO result; GPU status |
| 9 | Conclusions and limitations | Salma | 0.5 p | What worked, what did not; dropout without an outer code; independent-error model; memory (about 120 MiB per MiB of input); next steps |
| | References | Lama | | Papers from STORAGE_COMPARISON.md and ERROR_MODEL.md |

The EuroHPC scale-up plan is a separate 1 to 2 page document: `docs/EUROHPC_PLAN.md` (Adam).

## Checks before submitting

- Every number in the text appears in a CSV or log in the repository.
- Every figure has axis labels, units, and a caption saying what it shows and what it means.
- Speedups state whether CPUs are hardware threads or physical cores.
- The report names the git tag (`final`) and the job IDs of the runs it uses.
- Each member's contribution is listed (CONTRIBUTIONS.md) and said in the video.
