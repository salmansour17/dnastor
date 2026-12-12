#!/bin/sh
# End-to-end checks on a small synthetic input (seconds, safe on a login node).
#   1. no errors          -> must be bit-exact
#   2. default errors     -> must be bit-exact at high coverage
#   3. determinism        -> serial and OpenMP runs give identical read counts
#                            and fingerprint (and MPI runs too, when built)
set -eu
cd "$(dirname "$0")/.."
BIN=bin
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
fail=0

stats() { grep -E '^(reads|result)' "$1" | sed 's/ | RS decode.*//'; }

echo "== 1. noiseless round trip"
$BIN/dnastor_serial --synthetic-mb 0.25 --coverage 20 --p-sub 0 --p-ins 0 --p-del 0 > "$TMP/a.txt"
grep -q "BIT-EXACT" "$TMP/a.txt" && echo "ok" || { echo "FAIL"; cat "$TMP/a.txt"; fail=1; }

echo "== 2. default error model, coverage 20"
$BIN/dnastor_serial --synthetic-mb 0.25 --coverage 20 > "$TMP/b.txt"
grep -q "BIT-EXACT" "$TMP/b.txt" && echo "ok" || { echo "FAIL"; cat "$TMP/b.txt"; fail=1; }

echo "== 3. determinism across builds"
$BIN/dnastor_serial --synthetic-mb 0.25 --coverage 5 --p-ins 0.002 --p-del 0.002 > "$TMP/s.txt"
stats "$TMP/s.txt" > "$TMP/s.ref"
for b in omp mpi hybrid; do
  [ -x "$BIN/dnastor_$b" ] || continue
  case $b in
    omp)    OMP_NUM_THREADS=4 $BIN/dnastor_omp --synthetic-mb 0.25 --coverage 5 --p-ins 0.002 --p-del 0.002 > "$TMP/$b.txt" ;;
    *)      if command -v srun >/dev/null 2>&1 && [ -n "${SLURM_JOB_ID:-}" ]; then L="srun -n 4"; else L="mpirun -n 4"; fi
            OMP_NUM_THREADS=2 $L $BIN/dnastor_$b --synthetic-mb 0.25 --coverage 5 --p-ins 0.002 --p-del 0.002 > "$TMP/$b.txt" ;;
  esac
  stats "$TMP/$b.txt" > "$TMP/$b.ref"
  if cmp -s "$TMP/s.ref" "$TMP/$b.ref"; then echo "ok   serial == $b"; else echo "FAIL serial != $b"; diff "$TMP/s.ref" "$TMP/$b.ref" || true; fail=1; fi
done

[ $fail -eq 0 ] && echo "all end-to-end checks passed" || { echo "end-to-end checks FAILED"; exit 1; }
