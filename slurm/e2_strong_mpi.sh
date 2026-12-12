#!/bin/bash
#SBATCH --job-name=e2-strong-mpi
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=01:30:00
#SBATCH --nodes=2
#SBATCH --ntasks-per-node=32
#SBATCH --cpus-per-task=1
#SBATCH --mem=32G
# E2: MPI strong scaling from 1 to 64 ranks, fixed 8 MiB input.
# E4:  32 ranks on one node vs 16 + 16 on two nodes.
# E4 needs a 2-node allocation; on one node it is skipped with a message
# instead of failing the whole job (the first run only got one node).
source slurm/common.sh
MB=${MB:-8}
PER_NODE=${SLURM_NTASKS_PER_NODE:-$SLURM_NTASKS}
for N in 1 2 4 8 16 32 64 128; do
  [ "$N" -le "$SLURM_NTASKS" ] || break
  NODES=$(( N > PER_NODE ? 2 : 1 ))
  for r in $(seq "$REPS"); do
    srun -N "$NODES" -n "$N" -c 1 ./bin/dnastor_mpi --synthetic-mb "$MB" \
      --csv "$RES/e2_strong_mpi.csv" --label "e2-mpi-${NODES}node"
  done
done
# E4: same 32 ranks spread over two nodes
if [ "${SLURM_NNODES:-1}" -lt 2 ]; then
  echo "E4 skipped: this job has ${SLURM_NNODES:-1} node; submit with 2 nodes to compare placements"
  exit 0
fi
for r in $(seq "$REPS"); do
  srun -N 2 -n 32 --ntasks-per-node=16 -c 1 ./bin/dnastor_mpi --synthetic-mb "$MB" \
    --csv "$RES/e4_nodes.csv" --label "e4-2node-16pn"
  srun -N 1 -n 32 -c 1 ./bin/dnastor_mpi --synthetic-mb "$MB" \
    --csv "$RES/e4_nodes.csv" --label "e4-1node-32pn"
done
