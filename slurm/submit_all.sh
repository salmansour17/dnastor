#!/bin/bash
# Submit the build + tests, then the experiments, which start only if the build succeeds.
#   bash slurm/submit_all.sh                 the whole final campaign (REPS=3 by default)
#   bash slurm/submit_all.sh e9 e10          only some; names below
#   REPS=1 bash slurm/submit_all.sh e1       one repetition, for a quick check
# CSVs go to results/final/ (set RESULTS=<folder> to change it); job logs to results/logs/.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p results/logs
declare -A JOBS=(
  [e1]=slurm/e1_baseline.sh        [e2_omp]=slurm/e2_strong_omp.sh   [e2_mpi]=slurm/e2_strong_mpi.sh
  [e2b]=slurm/e2b_physical_cores.sh [e3]=slurm/e3_weak_mpi.sh        [e5]=slurm/e5_hybrid.sh
  [e6e7]=slurm/e6_e7_sensitivity.sh [e8]=slurm/e8_schedule.sh       [e9]=slurm/e9_optimization.sh
  [e10]=slurm/e10_io.sh            [e11]=slurm/e11_profile.sh      [e12]=slurm/e12_optimization_ladder.sh
  [e13]=slurm/e13_gpu.sh                [e14]=slurm/e14_real_file.sh
)
ALL=(e1 e2_omp e2_mpi e2b e3 e5 e6e7 e8 e9 e10 e11 e12 e13 e14)
WANT=("$@"); [ ${#WANT[@]} -gt 0 ] || WANT=("${ALL[@]}")
for k in "${WANT[@]}"; do
  [ -n "${JOBS[$k]:-}" ] || { echo "Unknown experiment '$k'. Names: ${ALL[*]}"; exit 1; }
done

BUILD=$(sbatch --parsable slurm/build_test.sh)
echo "build + tests: job $BUILD"
for k in "${WANT[@]}"; do
  id=$(sbatch --parsable --dependency=afterok:"$BUILD" "${JOBS[$k]}")
  echo "$k: job $id"
done
echo "watch with: squeue -u \$USER    results land in ${RESULTS:-results/final}/"
