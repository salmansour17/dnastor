#!/bin/bash
#SBATCH --job-name=e13-gpu
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=00:45:00
#SBATCH --partition=gpu
#SBATCH --gres=gpu:1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=8
#SBATCH --hint=nomultithread
#SBATCH --mem=32G
# E13 (GPU): the decode step in CUDA, one GPU thread per read, against the CPU
# builds on the same node and the same input. Output must be identical (same reads,
# same fingerprint); the GPU line in the log splits the time into context setup,
# copy to the GPU, kernel and copy back. Built here because nvcc -arch=native
# compiles for the GPU it finds. On SciTech CUDA lives in a container: nvcc and
# the GPU program run through the cuda-exec wrapper from the hpc-course-cuda module.
source slurm/common.sh
set +u; module load hpc-course-cuda/12.8.1; set -u
nvidia-smi --query-gpu=name,memory.total,driver_version --format=csv | tee "$RES/e13_gpu_info.txt"
# GPU objects must come from the container's compiler: remove any built outside it
# (the container's linker rejects host-built non-PIE objects).
rm -f bin/gpu_*.o bin/dnastor_gpu
make -s serial omp gpu
for r in $(seq "$REPS"); do
  for MB in 1 4 8; do
    cuda-exec ./bin/dnastor_gpu --synthetic-mb "$MB" --csv "$RES/e13_gpu.csv" --label "e13-gpu-${MB}MiB" \
      | tee -a "$RES/e13_gpu_runs.txt"
    OMP_NUM_THREADS=$SLURM_CPUS_PER_TASK OMP_SCHEDULE=dynamic,64 ./bin/dnastor_omp --synthetic-mb "$MB" \
      --csv "$RES/e13_gpu.csv" --label "e13-cpu${SLURM_CPUS_PER_TASK}-${MB}MiB" | tee -a "$RES/e13_gpu_runs.txt"
  done
  ./bin/dnastor_serial --synthetic-mb 1 --csv "$RES/e13_gpu.csv" --label "e13-cpu1-1MiB" | tee -a "$RES/e13_gpu_runs.txt"
done
grep "^gpu " "$RES/e13_gpu_runs.txt" > "$RES/e13_gpu_breakdown.txt" || true
