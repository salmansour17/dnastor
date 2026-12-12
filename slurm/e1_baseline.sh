#!/bin/bash
#SBATCH --job-name=e1-baseline
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=01:00:00
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=1
#SBATCH --mem=8G
# E1: serial baseline (1 core, no MPI, no OpenMP) at three input sizes.
source slurm/common.sh
for MB in 1 2 4; do
  for r in $(seq "$REPS"); do
    ./bin/dnastor_serial --synthetic-mb "$MB" --csv results/e1_baseline.csv --label "e1-${MB}MiB"
  done
done
