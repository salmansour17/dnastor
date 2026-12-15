#!/bin/bash
#SBATCH --job-name=e14-real-file
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=00:30:00
#SBATCH --nodes=1
#SBATCH --ntasks=32
#SBATCH --cpus-per-task=1
#SBATCH --hint=nomultithread
#SBATCH --mem=32G
# E14: a real file through the whole pipeline. The E. coli K-12 reference genome
# (data/get_genome.sh) is encoded into DNA fragments, passed through the error
# channel, decoded on 32 cores with MPI and written back with MPI-IO; the rebuilt
# file is compared byte by byte with the original (cmp and SHA-256).
#   coverage 15: every fragment gets copies, so the file must come back identical
#   coverage 10: the default, where dropout can lose a few fragments (shown for contrast)
source slurm/common.sh
F=data/GCF_000005845.2_ASM584v2_genomic.fna
[ -s "$F" ] || bash data/get_genome.sh
make -s mpi
OUT="$RES/e14_decoded_genome.fna"
for r in $(seq "$REPS"); do
  srun -n 32 -c 1 --hint=nomultithread ./bin/dnastor_mpi --input "$F" --coverage 15 --output "$OUT" \
    --csv "$RES/e14_real_file.csv" --label "e14-genome-cov15"
done
{
  echo "E14 real file: $(head -1 "$F")"
  echo "original: $(stat -c %s "$F") bytes, sha256 $(sha256sum "$F" | cut -d' ' -f1)"
  echo "decoded:  $(stat -c %s "$OUT") bytes, sha256 $(sha256sum "$OUT" | cut -d' ' -f1)"
  if cmp -s "$F" "$OUT"; then echo "RESULT: IDENTICAL, the decoded genome equals the original byte for byte"
  else echo "RESULT: DIFFERENT, $(cmp -l "$F" "$OUT" | wc -l) bytes differ"; fi
} | tee "$RES/e14_check.txt"
rm -f "$OUT"
srun -n 32 -c 1 --hint=nomultithread ./bin/dnastor_mpi --input "$F" --coverage 10 \
  --csv "$RES/e14_real_file.csv" --label "e14-genome-cov10"
