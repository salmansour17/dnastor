#!/bin/bash
#SBATCH --job-name=e5-hybrid
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=01:00:00
#SBATCH --nodes=2
#SBATCH --ntasks-per-node=32
#SBATCH --cpus-per-task=1
#SBATCH --mem=32G
# E5: same 64 cores split as ranks x threads (64x1, 32x2, 16x4, 8x8, 4x16, 2x32).
source slurm/common.sh
MB=${MB:-8}
CORES=$SLURM_NTASKS                      # cores in the allocation (2 nodes)
export OMP_SCHEDULE=${OMP_SCHEDULE:-static}
for T in 1 2 4 8 16 32; do
  R=$(( CORES / T ))
  [ "$R" -ge 2 ] || break
  for r in $(seq "$REPS"); do
    OMP_NUM_THREADS=$T srun -N 2 -n "$R" --ntasks-per-node=$(( R / 2 )) -c "$T" \
      ./bin/dnastor_hybrid --synthetic-mb "$MB" --csv results/e5_hybrid.csv --label "e5-${R}x${T}-${OMP_SCHEDULE}"
  done
done
