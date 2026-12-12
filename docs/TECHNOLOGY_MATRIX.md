# Technology matrix

Owner: Habib Rahhal. This table goes into the report (section 8). Fill the last column from the final
campaign (`results/final/summary.md`); entries marked **[update]** are not measured yet.

| Technology | Tested | Used in final application | Main observation | Evidence |
|---|---|---|---|---|
| Slurm | Yes | Yes | Every build, test and experiment ran as a batch job; environment logged per job | `slurm/`, `results/logs/` |
| MPI (OpenMPI 4.1.5) | Yes | Yes | Block decomposition, two `MPI_Alltoallv` exchanges; 21.6× on 32 CPUs (16 cores), exchanges about 6.5% of the run **[update with 2 nodes]** | E2, E3, E4 |
| OpenMP | Yes | Yes | Threads over fragments and reads; 20.9× on 32 CPUs (16 cores) | E2, E2b |
| OpenMP scheduling | Yes | Yes (`dynamic,64`) | Barely matters (decode 6.00 s static vs 5.91 s dynamic): about 110,000 reads per thread average out the expensive ones | E8 |
| Hybrid MPI + OpenMP | Yes | Yes | **[update from E5]** | E5 |
| Hyperthreading (2 hardware threads per core) | Yes | n/a | Going from 1 to 2 CPUs gave 1.4×; one thread per physical core **[update from E2b]** | E2, E2b |
| MPI-IO (collective and independent) | Yes | Yes (collective, default) | **[update from E10]** | E10 |
| Gather to rank 0 + POSIX write | Yes | No | Reference for E10 **[update]** | E10 |
| Algorithmic optimization (dedup repair search) | Yes | Yes (default) | Same output, about 23% fewer Reed-Solomon decodes in local tests **[update from E9]** | E9 |
| gprof / perf | Yes | n/a | **[update from E11: hot functions, IPC, cache misses]** | E11 |
| OpenACC (GPU) | Not yet | No | Only if GPU access is granted; otherwise state it as future work | |
