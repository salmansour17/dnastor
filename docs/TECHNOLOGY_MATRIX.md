# Technology matrix

Owner: Habib Rahhal. Final values from the campaign in `results/final/` (medians of 3 repetitions,
E13 of 6). 

| Technology | Tested | Used in final application | Main observation | Evidence |
|---|---|---|---|---|
| Slurm | Yes | Yes | Every build, test and experiment ran as a batch job (jobs 45216 to 46299); environment logged per job | `slurm/`, `results/logs/` |
| MPI (OpenMPI 4.1.5) | Yes | Yes | 96% efficiency on 32 physical cores (30.7×); 36× on 64 ranks over 2 nodes; the exchange over TCP costs 41% when 32 ranks span 2 nodes | E2, E2b, E3, E4 |
| OpenMP | Yes | Yes | 89% efficiency on 32 physical cores (28.4×) | E2, E2b |
| OpenMP scheduling | Yes | Yes (`dynamic,64`) | All six schedules within 2% (3.84 to 3.91 s): about 110,000 reads per thread average out the expensive ones | E8 |
| Hybrid MPI + OpenMP | Yes | Yes | No gain over pure MPI: 64 × 1 is fastest (2.33 s); decoding has no shared data to reuse | E5 |
| Hyperthreading (2 hardware threads per core) | Yes | n/a | 1 to 2 CPUs gives 1.4× on hardware threads, 2.0× on physical cores; Slurm counts threads as CPUs | E2, E2b |
| MPI-IO (collective and independent) | Yes | Yes (collective, default) | File-system bound: 210 to 360 MiB/s for every method; `/scratch` is local to each node | E10 |
| Gather to rank 0 + POSIX write | Yes | No | Slowest at 1 GiB (about 216 MiB/s): one writer | E10 |
| Dedup repair search (optimization 1) | Yes | Yes (default) | 23 to 24% fewer Reed-Solomon decodes, 1.28× faster, identical output | E9, E12 |
| GF(2^8) product table (optimization 2) | Yes | Yes (default) | Together with dedup: 2.49× faster on 1 core, 2.11× on 16 cores, identical output | E12 |
| CUDA (GPU, RTX 6000 Ada) | Yes | Separate build (`make gpu`) | Decoding 4.8× faster than 8 cores of the same node; copies 3 to 6% of decode time; identical output | E13 |
| gprof | Yes | n/a | 96.2% of time in `rs_decode`, 7.3 M calls for 438 k reads | E11 |
| perf | Tried | n/a | Not installed on SciTech | E11 log |
| Amdahl / Gustafson / Karp-Flatt models | Yes | n/a | Serial fraction 0.15% (MPI) and 0.40% (OpenMP) per physical core | `scripts/model.py`, `results/final/model.md` |
