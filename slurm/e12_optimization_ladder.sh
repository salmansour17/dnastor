#!/bin/bash
#SBATCH --job-name=e12-ladder
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=01:00:00
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=16
#SBATCH --hint=nomultithread
#SBATCH --mem=16G
# E12: the two optimizations one after the other, same input and seed:
#   v0  original: naive repair search, log/exp field arithmetic
#   v1  + dedup repair search (E9)
#   v2  + 256 x 256 product table for GF(2^8) multiplication (rs.c)
# All three must give the same reads and fingerprint; only the time changes.
# One core (2 MiB) and 16 threads on 16 physical cores (8 MiB), alternating versions.
source slurm/common.sh
make -s gflog serial omp
for r in $(seq "$REPS"); do
  for v in v0 v1 v2; do
    case $v in
      v0) S=./bin/dnastor_serial_gflog; O=./bin/dnastor_omp_gflog; M=naive ;;
      v1) S=./bin/dnastor_serial_gflog; O=./bin/dnastor_omp_gflog; M=dedup ;;
      v2) S=./bin/dnastor_serial;       O=./bin/dnastor_omp;       M=dedup ;;
    esac
    srun -n 1 -c 1 "$S" --synthetic-mb 2 --repair-mode "$M" \
      --csv "$RES/e12_ladder.csv" --label "e12-serial-$v"
    OMP_NUM_THREADS=16 OMP_SCHEDULE=dynamic,64 srun -n 1 -c 16 "$O" --synthetic-mb 8 --repair-mode "$M" \
      --csv "$RES/e12_ladder.csv" --label "e12-omp16-$v"
  done
done
