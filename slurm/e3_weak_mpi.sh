#!/bin/bash
#SBATCH --job-name=e3-weak-mpi
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=01:00:00
#SBATCH --nodes=2
#SBATCH --ntasks-per-node=32
#SBATCH --cpus-per-task=1
#SBATCH --mem=32G
# E3: MPI weak scaling, MB_PER_RANK of input per rank (total grows with ranks).
source slurm/common.sh
MB_PER_RANK=${MB_PER_RANK:-1}
PER_NODE=$SLURM_NTASKS_PER_NODE
for N in 1 2 4 8 16 32 64 128; do
  [ "$N" -le "$SLURM_NTASKS" ] || break
  NODES=$(( N > PER_NODE ? 2 : 1 ))
  for r in $(seq "$REPS"); do
    srun -N "$NODES" -n "$N" -c 1 ./bin/dnastor_mpi --synthetic-mb $(( N * MB_PER_RANK )) \
      --csv results/e3_weak_mpi.csv --label "e3-weak-${MB_PER_RANK}MiBpr"
  done
done
