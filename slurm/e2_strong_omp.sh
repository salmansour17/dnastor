#!/bin/bash
#SBATCH --job-name=e2-strong-omp
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=01:00:00
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=32
#SBATCH --mem=16G
# E2a: OpenMP strong scaling on one node, fixed 4 MiB input.
# Set --cpus-per-task to the core count of a SciTech node.
source slurm/common.sh
MB=${MB:-4}
export OMP_SCHEDULE=${OMP_SCHEDULE:-static}
for T in 1 2 4 8 16 32 64 128; do
  [ "$T" -le "$SLURM_CPUS_PER_TASK" ] || break
  for r in $(seq "$REPS"); do
    OMP_NUM_THREADS=$T srun -n 1 -c "$T" ./bin/dnastor_omp --synthetic-mb "$MB" \
      --csv results/e2_strong_omp.csv --label "e2-omp-${OMP_SCHEDULE}"
  done
done
