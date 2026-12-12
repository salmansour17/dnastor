#!/bin/bash
#SBATCH --job-name=e8-schedule
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=00:45:00
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=16
#SBATCH --mem=16G
# E8: OpenMP schedule of the decode loop. Reads that need indel repair cost
# hundreds of times more than clean reads, so static chunks are uneven.
source slurm/common.sh
MB=${MB:-4}
export OMP_NUM_THREADS=$SLURM_CPUS_PER_TASK
for S in static static,1 dynamic,1 dynamic,64 dynamic,1024 guided; do
  for r in $(seq "$REPS"); do
    OMP_SCHEDULE=$S srun -n 1 -c "$OMP_NUM_THREADS" ./bin/dnastor_omp --synthetic-mb "$MB" \
      --csv results/e8_schedule.csv --label "e8-${S//,/:}"
  done
done
