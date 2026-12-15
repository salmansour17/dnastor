#!/bin/bash
# Download the real dataset for E14: the complete reference genome of
# Escherichia coli K-12 MG1655 (NCBI RefSeq assembly GCF_000005845.2), about 4.6 MB
# of FASTA text. Not stored in the repository; run this to get it.
#   bash data/get_genome.sh
set -euo pipefail
cd "$(dirname "$0")"
NAME=GCF_000005845.2_ASM584v2_genomic.fna
URL=https://ftp.ncbi.nlm.nih.gov/genomes/all/GCF/000/005/845/GCF_000005845.2_ASM584v2/$NAME.gz
if [ ! -s "$NAME" ]; then
  if command -v wget >/dev/null 2>&1; then wget -q "$URL"; else curl -fsSLO "$URL"; fi
  gunzip -f "$NAME.gz"
fi
ls -l "$NAME"
head -1 "$NAME"
sha256sum "$NAME"
