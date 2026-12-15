# dnastor: Hard Drives Made of DNA

HPC group project, Group 4: Salma Alnsour, Sanad Albilleh, Lama Moucattash, Adam Khoury, Issam Arida, Habib Rahhal.

`dnastor` simulates DNA data storage end to end and measures how it scales on an HPC cluster. It turns a file into DNA fragments (oligos), simulates the errors of synthesis and sequencing, then decodes the reads back into the file and checks that every byte came back.

```
input file -> encode -> channel (errors) -> shuffle reads -> decode + indel repair -> vote -> verify
```

| Step | What happens | Parallel technique |
|---|---|---|
| encode | 24 data bytes + 4-byte index + Reed-Solomon parity per oligo, whitened, 2 bits per base (160 bases) | OpenMP over oligos |
| channel | Poisson number of read copies (0 = dropout); per-base substitutions, insertions, deletions | OpenMP over oligos |
| shuffle | every read goes to a pseudo-random rank: the unordered pool a sequencer returns | `MPI_Alltoallv` |
| decode | RS decode each read; reads with one insertion or deletion are repaired by searching the candidate fixes | OpenMP over reads (`schedule(runtime)`) |
| route | recovered fragments go to the rank that owns them | `MPI_Alltoallv` |
| vote | majority vote per fragment, rebuild, compare with the input | per rank |
| write | optional output file | MPI-IO collective (default), independent, or gather on rank 0 |

All randomness comes from counter-based streams keyed by (seed, oligo, copy), so a run gives **the same reads, counts and fingerprint for any number of ranks or threads**. `make test` checks this.

Design, experiment plan and timeline: [docs/PLAN.md](docs/PLAN.md). Error model: [docs/ERROR_MODEL.md](docs/ERROR_MODEL.md).

## Build

```bash
source env/modules.sh        # GCC 12.3.0 + OpenMPI 4.1.5 on SciTech
make all                     # bin/dnastor_{serial,omp,mpi,hybrid} and bin/gen_field
make test                    # unit tests + end-to-end checks (run inside a job: sbatch slurm/build_test.sh)
make profile                 # bin/dnastor_prof, instrumented for gprof (E11)
make gflog                   # builds with the earlier log/exp field arithmetic (E12 baseline)
make gpu                     # CUDA build, inside a GPU job after: module load hpc-course-cuda/12.8.1
```

On SciTech CUDA runs in a container: the GPU program is started with `cuda-exec ./bin/dnastor_gpu ...`.

## Run

```bash
./bin/dnastor_serial --synthetic-mb 1                          # 1 MiB generated in memory
./bin/dnastor_serial --input data/sample.bin --output out.bin  # a real file
OMP_NUM_THREADS=8 OMP_SCHEDULE=dynamic,64 ./bin/dnastor_omp --synthetic-mb 4
srun -n 16 ./bin/dnastor_mpi --synthetic-mb 8 --csv results/my.csv --label test
srun -n 16 ./bin/dnastor_mpi --synthetic-mb 1024 --io-bench --io independent --output /scratch/out.bin
```

| Option | Meaning | Default |
|---|---|---|
| `--coverage X` | mean read copies per oligo | 10 |
| `--p-sub`, `--p-ins`, `--p-del` | per-base error rates | 0.005, 0.0005, 0.0005 |
| `--nsym N` | Reed-Solomon parity bytes | 12 |
| `--repair-mode M` | `dedup` skips repair candidates that repeat an earlier one; `naive` tries all (same result) | dedup |
| `--no-repair` | do not repair reads with one insertion or deletion | |
| `--io M` | how MPI writes `--output`: `collective`, `independent`, `gather` | collective |
| `--io-bench` | only time writing the input to `--output` (E10) | |
| `--seed S` | random seed | 42 |

Each run prints a summary and, with `--csv`, appends one row with the configuration, read statistics, recovery result and the time of every phase (slowest rank and mean over ranks).

## Experiments on SciTech

```bash
mkdir -p results/logs
bash slurm/submit_all.sh                  # build + tests, then the whole final campaign (3 repetitions)
REPS=1 bash slurm/submit_all.sh e9 e10    # a subset, one repetition
python3 scripts/plot_results.py results/final   # figures in results/final/figures, table in results/final/summary.md
python3 scripts/model.py results/final          # Amdahl, Gustafson and Karp-Flatt fits
```

| Script | Experiment |
|---|---|
| `slurm/build_test.sh` | build all variants, unit tests, determinism and output-file checks |
| `slurm/e1_baseline.sh` | E1 serial baseline, 1 / 2 / 4 MiB |
| `slurm/e2_strong_omp.sh` | E2 OpenMP strong scaling, 1 node |
| `slurm/e2_strong_mpi.sh` | E2 MPI strong scaling 1 to 64 ranks, plus E4 one vs two nodes |
| `slurm/e2b_physical_cores.sh` | E2b E2 with one thread per physical core |
| `slurm/e3_weak_mpi.sh` | E3 MPI weak scaling |
| `slurm/e5_hybrid.sh` | E5 ranks x threads on 64 cores |
| `slurm/e6_e7_sensitivity.sh` | E6 error rates, E7 coverage |
| `slurm/e8_schedule.sh` | E8 OpenMP schedule of the decode loop |
| `slurm/e9_optimization.sh` | E9 repair search before (naive) and after (dedup) |
| `slurm/e10_io.sh` | E10 output writing: MPI-IO collective, independent, gather, POSIX |
| `slurm/e11_profile.sh` | E11 profiling with gprof and, where allowed, perf |
| `slurm/e12_optimization_ladder.sh` | E12 original vs dedup repair vs product-table arithmetic |
| `slurm/e13_gpu.sh` | E13 decode on the GPU (CUDA) vs 8 CPU cores on the same node |
| `slurm/e14_real_file.sh` | E14 the E. coli genome (`data/get_genome.sh`) end to end, checked byte for byte |

`results/` holds the first runs (23 November, jobs 36770 to 36780); `results/final/` the final campaign.

## Repository layout

```
src/      C sources        tests/    unit + end-to-end tests
slurm/    job scripts      env/      modules, environment capture
scripts/  plotting         results/  CSVs, logs, figures
docs/     report, EuroHPC plan, slides and video script, plan, error model, storage comparison, technology matrix
```

## Contributions

See [CONTRIBUTIONS.md](CONTRIBUTIONS.md).
