# Reproducing the main results

Everything runs on the SciTech cluster through Slurm. Start from a clean clone.

## 1. Environment

```bash
git clone <repository-url> dna-hpc && cd dna-hpc
git checkout <tag used in the report>      # every CSV row records the commit
source env/modules.sh                       # module load OpenMPI/4.1.5-GCC-12.3.0
mkdir -p results/logs
```

Compiler flags: `make flags`. Each job also saves `results/logs/env_<jobid>.txt` with modules, compiler versions, CPU model and OpenMP / Slurm variables.

## 2. Build and verify

```bash
sbatch slurm/build_test.sh
```

The job log (`results/logs/dnastor-build_<jobid>.out`) must end with `all tests passed` and `all end-to-end checks passed`. The end-to-end check runs the same input through the serial, OpenMP, MPI and hybrid builds and requires identical read counts and output fingerprint.

## 3. Experiments

```bash
bash slurm/submit_all.sh           # or name a subset: e1 e2_omp e2_mpi e3 e5 e6e7 e8
```

Defaults: seed 42, coverage 10, substitution 0.005, insertion 0.0005, deletion 0.0005, RS parity 12 bytes, 3 repetitions (`REPS`), input generated in memory with `--synthetic-mb` (same bytes as `bin/gen_field`).

## 4. Figures and tables

```bash
python3 -m pip install --user matplotlib   # once
python3 scripts/plot_results.py
```

Figures go to `results/figures/`, the median table to `results/summary.md`.

## 5. What should match

- Read counts, repaired / failed reads, oligos lost and the output fingerprint are deterministic: they must match our CSVs exactly for the same parameters, whatever the rank or thread count.
- Times vary with node load. Expect our medians within roughly 10%.
