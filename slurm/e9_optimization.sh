#!/bin/bash
#SBATCH --job-name=e9-optimization
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=01:00:00
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=16
#SBATCH --mem=16G
# E9: the indel-repair optimization, before (naive) and after (dedup).
# Same input, same seed: both modes must give the same reads and fingerprint;
# only the number of Reed-Solomon decodes (rs_attempts) and the time change.
# Runs on one core and on 16 OpenMP threads, alternating the modes so node
# load affects both equally.
source slurm/common.sh
for r in $(seq "$REPS"); do
  for M in naive dedup; do
    srun -n 1 -c 1 ./bin/dnastor_serial --synthetic-mb 2 --repair-mode "$M" \
      --csv "$RES/e9_optimization.csv" --label "e9-serial-$M"
    OMP_NUM_THREADS=16 OMP_SCHEDULE=dynamic,64 srun -n 1 -c 16 ./bin/dnastor_omp --synthetic-mb 8 \
      --repair-mode "$M" --csv "$RES/e9_optimization.csv" --label "e9-omp16-$M"
  done
done
