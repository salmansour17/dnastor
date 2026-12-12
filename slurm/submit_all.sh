#!/bin/bash
# Submit the build + tests, then every experiment once the build succeeds.
#   bash slurm/submit_all.sh            all experiments
#   bash slurm/submit_all.sh e1 e2_omp  only some (names: e1 e2_omp e2_mpi e3 e5 e6e7 e8)
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p results/logs
declare -A JOBS=(
  [e1]=slurm/e1_baseline.sh   [e2_omp]=slurm/e2_strong_omp.sh  [e2_mpi]=slurm/e2_strong_mpi.sh
  [e3]=slurm/e3_weak_mpi.sh   [e5]=slurm/e5_hybrid.sh          [e6e7]=slurm/e6_e7_sensitivity.sh
  [e8]=slurm/e8_schedule.sh
)
WANT=("$@"); [ ${#WANT[@]} -gt 0 ] || WANT=(e1 e2_omp e2_mpi e3 e5 e6e7 e8)

BUILD=$(sbatch --parsable slurm/build_test.sh)
echo "build + tests: job $BUILD"
for k in "${WANT[@]}"; do
  id=$(sbatch --parsable --dependency=afterok:"$BUILD" "${JOBS[$k]}")
  echo "$k: job $id"
done
echo "watch with: squeue -u \$USER    results land in results/*.csv"
