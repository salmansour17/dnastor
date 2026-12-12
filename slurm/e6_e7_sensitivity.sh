#!/bin/bash
#SBATCH --job-name=e6e7-sensitivity
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=01:00:00
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=16
#SBATCH --mem=16G
# E6: sensitivity to the sequencing error rates.
# E7: sensitivity to coverage (read copies per oligo): cost vs reliability.
source slurm/common.sh
MB=${MB:-1}
export OMP_NUM_THREADS=$SLURM_CPUS_PER_TASK
export OMP_SCHEDULE=${OMP_SCHEDULE:-dynamic,64}
run() { srun -n 1 -c "$OMP_NUM_THREADS" ./bin/dnastor_omp --synthetic-mb "$MB" "$@"; }

for r in $(seq "$REPS"); do
  for INDEL in 0 0.00025 0.0005 0.001 0.002 0.004; do
    run --p-ins "$INDEL" --p-del "$INDEL" --csv results/e6_indel.csv --label "e6-indel"
  done
  for SUB in 0.001 0.005 0.01 0.02 0.03; do
    run --p-sub "$SUB" --csv results/e6_sub.csv --label "e6-sub"
  done
  for COV in 1 2 3 5 8 10 15 20; do
    run --coverage "$COV" --csv results/e7_coverage.csv --label "e7-coverage"
  done
done
