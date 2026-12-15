# Reproducing the main results

Everything runs on the SciTech cluster through Slurm. Start from a clean clone.

## 1. Environment

```bash
git clone <repository-url> dnastor && cd dnastor
git checkout final                          # the tag used in the report; every CSV row records the commit
source env/modules.sh                       # module load OpenMPI/4.1.5-GCC-12.3.0
mkdir -p results/logs
```

Compiler flags: `make flags`. Each job also saves `results/logs/env_<jobid>.txt` with modules, compiler versions, CPU model and OpenMP / Slurm variables.

## 2. Build and verify

```bash
sbatch slurm/build_test.sh
```

The job log (`results/logs/dnastor-build_<jobid>.out`) must end with `all tests passed` and `all end-to-end checks passed`. The end-to-end check runs the same input through the serial, OpenMP, MPI and hybrid builds and requires identical read counts and output fingerprint, the same result from the naive and dedup repair searches, and a decoded output file identical to the input for every `--io` mode.

## 3. Experiments

```bash
bash data/get_genome.sh            # E14 input: E. coli K-12 genome from NCBI (about 4.6 MB)
bash slurm/submit_all.sh           # or a subset: e1 e2_omp e2_mpi e2b e3 e5 e6e7 e8 e9 e10 e11 e12 e13 e14
```

CSVs go to `results/final/`. Defaults: seed 42, coverage 10, substitution 0.005, insertion 0.0005, deletion 0.0005, RS parity 12 bytes, dedup repair search, MPI-IO collective writes, 3 repetitions (`REPS`), input generated in memory with `--synthetic-mb` (same bytes as `bin/gen_field`).

## 4. Figures and tables

```bash
python3 -m pip install --user matplotlib   # once
python3 scripts/plot_results.py results/final
python3 scripts/model.py results/final      # Amdahl, Gustafson and Karp-Flatt fits
```

If pip refuses to install system-wide (as on SciTech), use a virtual environment:
`python3 -m venv ~/plotenv && ~/plotenv/bin/pip install matplotlib`, then run the scripts with `~/plotenv/bin/python`.

Figures go to `results/final/figures/`, the median table to `results/final/summary.md`. Profiling output (E11) is in `results/final/profile/`.

## 5. What should match

- Read counts, repaired / failed reads, oligos lost and the output fingerprint are deterministic: they must match our CSVs exactly for the same parameters, whatever the rank or thread count.
- E9 and E12: naive and dedup repair, and log/exp and product-table arithmetic, must give the same reads and fingerprint; only the number of decodes and the time differ.
- E13: the GPU build must give the same reads and fingerprint as the CPU builds. It runs on the `gpu` partition through the course CUDA container (`module load hpc-course-cuda/12.8.1`, `cuda-exec`).
- E14: `results/final/e14_check.txt` must say IDENTICAL: the decoded genome equals the original byte for byte (same SHA-256).
- E10 writes to `$HOME` by default: `/scratch` on SciTech is local to each node, so multi-node writes there fail.
- Times vary with node load and with which node Slurm picks (SciTech nodes differ). Expect our medians within roughly 10% on the same node type.
- Slurm counts hardware threads as CPUs: 2 per physical core on SciTech. E2b uses one thread per core.
