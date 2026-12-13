#!/bin/bash
#SBATCH --job-name=e10-io
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=00:45:00
#SBATCH --nodes=2
#SBATCH --ntasks-per-node=32
#SBATCH --cpus-per-task=1
#SBATCH --mem=32G
# E10 (additional HPC technology): how to write the output file.
#   collective   MPI-IO MPI_File_write_at_all
#   independent  MPI-IO MPI_File_write_at
#   gather       MPI_Gatherv to rank 0, then one POSIX fwrite
#   posix        serial build, one process, one fwrite (reference)
# --io-bench skips the DNA pipeline and times only the write, so large files are cheap to test.
# Files go to $IO_DIR (default: $HOME) and are deleted after. The folder must be on a file
# system shared by all nodes: on SciTech, /scratch ($SCRATCH) is a separate local disk on each
# node, so ranks placed on another node than the batch script cannot see the folder.
# Every run writes its own file name: on a network file system, deleting a file and
# recreating it under the same name straight away can fail. Each write is synced to
# storage before the clock stops, so the bandwidth is not just the page cache.
# A failed run is reported and the campaign goes on with the next one.
source slurm/common.sh
DIR=${IO_DIR:-$HOME}/dnastor_io_${SLURM_JOB_ID:-local}
mkdir -p "$DIR"
trap 'rm -rf "$DIR"' EXIT
PER_NODE=${SLURM_NTASKS_PER_NODE:-$SLURM_NTASKS}
run=0
for MB in 256 1024; do
  for r in $(seq "$REPS"); do
    run=$((run + 1)); OUT="$DIR/out_$run.bin"
    ./bin/dnastor_serial --synthetic-mb "$MB" --io-bench --output "$OUT" \
      --csv "$RES/e10_io.csv" --label "e10-posix-${MB}MiB" || echo "E10 run $run (posix, $MB MiB) FAILED"
    rm -f "$OUT"
  done
  for N in 4 16 32 64; do
    [ "$N" -le "$SLURM_NTASKS" ] || break
    NODES=$(( N > PER_NODE ? 2 : 1 ))
    for io in collective independent gather; do
      for r in $(seq "$REPS"); do
        run=$((run + 1)); OUT="$DIR/out_$run.bin"
        srun -N "$NODES" -n "$N" -c 1 ./bin/dnastor_mpi --synthetic-mb "$MB" --io-bench --io "$io" \
          --output "$OUT" --csv "$RES/e10_io.csv" --label "e10-$io-${MB}MiB" \
          || echo "E10 run $run ($io, $N ranks, $MB MiB) FAILED"
        rm -f "$OUT"
      done
    done
  done
done
