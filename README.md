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
| decode | RS decode each read; reads with one insertion or deletion are repaired by trying every position | OpenMP over reads (`schedule(runtime)`) |
| route | recovered fragments go to the rank that owns them | `MPI_Alltoallv` |
| vote | majority vote per fragment, rebuild, compare with the input | per rank |

All randomness comes from counter-based streams keyed by (seed, oligo, copy), so a run gives **the same reads, counts and fingerprint for any number of ranks or threads**. `make test` checks this.

See [docs/PLAN.md](docs/PLAN.md) for the full design, experiment plan and timeline.

## Build

```bash
source env/modules.sh        # GCC + OpenMPI (check the module name on SciTech)
make all                     # bin/dnastor_{serial,omp,mpi,hybrid} and bin/gen_field
make test                    # unit tests + end-to-end checks (run inside a job, see below)
```

## Run

```bash
./bin/dnastor_serial --synthetic-mb 1                          # 1 MiB generated in memory
./bin/dnastor_serial --input data/sample.bin --output out.bin  # a real file
OMP_NUM_THREADS=8 OMP_SCHEDULE=dynamic,64 ./bin/dnastor_omp --synthetic-mb 4
srun -n 16 ./bin/dnastor_mpi --synthetic-mb 8 --csv results/my.csv --label test
```

Main options: `--coverage` (mean copies per oligo, default 10), `--p-sub`, `--p-ins`, `--p-del` (per-base error rates, defaults 0.005 / 0.0005 / 0.0005), `--nsym` (RS parity bytes, default 12), `--no-repair`, `--seed`. Run `--help` for the full list.

Each run prints a summary and, with `--csv`, appends one row with the configuration, read statistics, recovery result and the time of every phase (slowest rank and mean over ranks).

## Experiments on SciTech

```bash
mkdir -p results/logs
bash slurm/submit_all.sh                  # build + tests, then all experiments
REPS=1 bash slurm/submit_all.sh e1 e2_omp # quick subset, one repetition
python3 scripts/plot_results.py           # figures in results/figures, table in results/summary.md
```

| Script | Experiment |
|---|---|
| `slurm/build_test.sh` | build all variants, unit tests, determinism check |
| `slurm/e1_baseline.sh` | E1 serial baseline, 1 / 2 / 4 MiB |
| `slurm/e2_strong_omp.sh` | E2 OpenMP strong scaling, 1 node |
| `slurm/e2_strong_mpi.sh` | E2 MPI strong scaling 1 to 64 ranks, plus E4 one vs two nodes |
| `slurm/e3_weak_mpi.sh` | E3 MPI weak scaling |
| `slurm/e5_hybrid.sh` | E5 ranks x threads on 64 cores |
| `slurm/e6_e7_sensitivity.sh` | E6 error rates, E7 coverage |
| `slurm/e8_schedule.sh` | E8 OpenMP schedule of the decode loop |

Before the first submission, set `--cpus-per-task` / `--ntasks-per-node` in the scripts to the core count of a SciTech node (`sinfo -o "%P %c %m"`).

## Repository layout

```
src/      C sources        tests/    unit + end-to-end tests
slurm/    job scripts      env/      modules, environment capture
scripts/  plotting         results/  CSVs, logs, figures
docs/     plan, report, slides, EuroHPC plan
```

## Status

Working: encoder, Reed-Solomon RS(40,28) codec, channel model, indel repair, voting, verification, MPI + OpenMP pipeline, Slurm experiment scripts.
Next: outer code across oligos (recover dropouts), optimizations, OpenACC GPU experiment. See `docs/PLAN.md`.
