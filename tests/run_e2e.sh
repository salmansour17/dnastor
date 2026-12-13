#!/bin/sh
# End-to-end checks on a small synthetic input (seconds, safe on a login node).
#   1. no errors          -> must be bit-exact
#   2. default errors     -> must be bit-exact at high coverage
#   3. determinism        -> serial and OpenMP runs give identical read counts
#                            and fingerprint (and MPI runs too, when built)
#   4. repair modes       -> naive and dedup repair give identical results
#   5. output file        -> the decoded file equals the input, for every
#                            output mode of every build
#   6. field arithmetic   -> product-table and log/exp builds give identical results
set -eu
cd "$(dirname "$0")/.."
BIN=bin
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
fail=0

stats() { grep -E '^(reads|result)' "$1" | sed 's/ | RS decode.*//'; }
if command -v srun >/dev/null 2>&1 && [ -n "${SLURM_JOB_ID:-}" ]; then MPIRUN="srun -n 4"; else MPIRUN="mpirun -n 4"; fi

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
    *)      OMP_NUM_THREADS=2 $MPIRUN $BIN/dnastor_$b --synthetic-mb 0.25 --coverage 5 --p-ins 0.002 --p-del 0.002 > "$TMP/$b.txt" ;;
  esac
  stats "$TMP/$b.txt" > "$TMP/$b.ref"
  if cmp -s "$TMP/s.ref" "$TMP/$b.ref"; then echo "ok   serial == $b"; else echo "FAIL serial != $b"; diff "$TMP/s.ref" "$TMP/$b.ref" || true; fail=1; fi
done

echo "== 4. naive and dedup repair give the same result"
$BIN/dnastor_serial --synthetic-mb 0.25 --coverage 5 --p-ins 0.002 --p-del 0.002 --repair-mode naive > "$TMP/naive.txt"
stats "$TMP/naive.txt" > "$TMP/naive.ref"
if cmp -s "$TMP/s.ref" "$TMP/naive.ref"; then echo "ok   naive == dedup"; else echo "FAIL naive != dedup"; diff "$TMP/s.ref" "$TMP/naive.ref" || true; fail=1; fi

echo "== 5. decoded output file equals the input"
$BIN/dnastor_serial --synthetic-mb 0.25 --io-bench --output "$TMP/input.bin" > /dev/null
check_file() {  # $1 = description, $2 = file
  if cmp -s "$TMP/input.bin" "$2"; then echo "ok   $1"; else echo "FAIL $1: output differs from input"; fail=1; fi
}
$BIN/dnastor_serial --synthetic-mb 0.25 --coverage 20 --p-sub 0 --p-ins 0 --p-del 0 --output "$TMP/serial.bin" > /dev/null
check_file "serial output" "$TMP/serial.bin"
for b in mpi hybrid; do
  [ -x "$BIN/dnastor_$b" ] || continue
  for io in collective independent gather; do
    OMP_NUM_THREADS=2 $MPIRUN $BIN/dnastor_$b --synthetic-mb 0.25 --coverage 20 --p-sub 0 --p-ins 0 --p-del 0 \
      --io "$io" --output "$TMP/$b-$io.bin" > /dev/null
    check_file "$b output, --io $io" "$TMP/$b-$io.bin"
  done
done

echo "== 6. product-table and log/exp field arithmetic give the same result"
if [ -x "$BIN/dnastor_serial_gflog" ]; then
  $BIN/dnastor_serial_gflog --synthetic-mb 0.25 --coverage 5 --p-ins 0.002 --p-del 0.002 > "$TMP/gflog.txt"
  stats "$TMP/gflog.txt" > "$TMP/gflog.ref"
  if cmp -s "$TMP/s.ref" "$TMP/gflog.ref"; then echo "ok   table == log/exp"; else echo "FAIL table != log/exp"; diff "$TMP/s.ref" "$TMP/gflog.ref" || true; fail=1; fi
else
  echo "skipped (build bin/dnastor_serial_gflog with make gflog)"
fi

[ $fail -eq 0 ] && echo "all end-to-end checks passed" || { echo "end-to-end checks FAILED"; exit 1; }
