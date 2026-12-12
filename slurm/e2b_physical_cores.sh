#!/bin/bash
#SBATCH --job-name=e2b-physical
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=01:30:00
#SBATCH --nodes=1
#SBATCH --ntasks=32
#SBATCH --cpus-per-task=1
#SBATCH --hint=nomultithread
#SBATCH --mem=32G
# E2b: E2 again with ONE thread per PHYSICAL core.
# The first runs showed that Slurm counts hardware threads as CPUs (2 per core):
# a 1-CPU job got 2 CPUs, and going from 1 to 2 CPUs gave only 1.4x. So "32 CPUs"
# was 16 physical cores. With --hint=nomultithread each thread or rank gets a
# core of its own, which tests that explanation.
source slurm/common.sh
export OMP_SCHEDULE=${OMP_SCHEDULE:-dynamic,64}
for T in 1 2 4 8 16 32; do
  [ "$T" -le "$SLURM_NTASKS" ] || break
  for r in $(seq "$REPS"); do
    OMP_NUM_THREADS=$T srun -n 1 -c "$T" --hint=nomultithread ./bin/dnastor_omp --synthetic-mb 4 \
      --csv "$RES/e2b_physical_omp.csv" --label "e2b-omp-physical"
  done
done
for N in 1 2 4 8 16 32; do
  [ "$N" -le "$SLURM_NTASKS" ] || break
  for r in $(seq "$REPS"); do
    srun -n "$N" -c 1 --hint=nomultithread ./bin/dnastor_mpi --synthetic-mb 8 \
      --csv "$RES/e2b_physical_mpi.csv" --label "e2b-mpi-physical"
  done
done
