#!/bin/bash
#SBATCH --job-name=dnastor-build
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=00:15:00
#SBATCH --nodes=1
#SBATCH --ntasks=4
#SBATCH --cpus-per-task=2
#SBATCH --mem=4G
# Build all four variants and run the unit + end-to-end tests
# (including serial == OpenMP == MPI == hybrid determinism).
source slurm/common.sh
make clean
make all
make test
