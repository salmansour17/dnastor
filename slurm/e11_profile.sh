#!/bin/bash
#SBATCH --job-name=e11-profile
#SBATCH --output=results/logs/%x_%j.out
#SBATCH --time=00:30:00
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=16
#SBATCH --mem=16G
# E11: profiling evidence for the bottleneck analysis.
#   gprof  (always works with GCC): which functions take the time, call counts
#   perf   (if the cluster allows it): hardware counters (IPC, cache and branch
#          misses) on 1 core and on 16 threads, plus a sampled hot-spot report
# Everything goes to $RES/profile/.
source slurm/common.sh
OUT="$RES/profile"
mkdir -p "$OUT"
MB=${MB:-1}
ROOT=$(pwd)

echo "== gprof (bin/dnastor_prof, built with -pg)"
make -s profile
(cd "$OUT" && "$ROOT/bin/dnastor_prof" --synthetic-mb "$MB" > run_gprof.txt)
gprof -b bin/dnastor_prof "$OUT/gmon.out" > "$OUT/gprof.txt"
head -30 "$OUT/gprof.txt"

echo "== perf"
set +u; module load perf >/dev/null 2>&1 || true; set -u
if command -v perf >/dev/null 2>&1; then
  EVENTS=task-clock,cycles,instructions,cache-references,cache-misses,branches,branch-misses
  perf stat -e "$EVENTS" -o "$OUT/perf_stat_1core.txt" \
    ./bin/dnastor_serial --synthetic-mb "$MB" > "$OUT/run_perf_1core.txt" \
    || echo "perf stat (1 core) failed: see $OUT/perf_stat_1core.txt"
  OMP_NUM_THREADS=16 perf stat -e "$EVENTS" -o "$OUT/perf_stat_16threads.txt" \
    ./bin/dnastor_omp --synthetic-mb "$((MB * 4))" > "$OUT/run_perf_16threads.txt" \
    || echo "perf stat (16 threads) failed: see $OUT/perf_stat_16threads.txt"
  if perf record -o "$OUT/perf.data" ./bin/dnastor_serial --synthetic-mb "$MB" > /dev/null 2>&1; then
    perf report -i "$OUT/perf.data" --stdio --no-children --percent-limit 1 > "$OUT/perf_report.txt" 2>/dev/null
    rm -f "$OUT/perf.data"
    head -40 "$OUT/perf_report.txt"
  else
    echo "perf record is not allowed on this node (perf_event_paranoid); gprof above is the hot-spot evidence"
  fi
  cat "$OUT/perf_stat_1core.txt" "$OUT/perf_stat_16threads.txt" 2>/dev/null
else
  echo "perf is not installed; gprof above is the profiling evidence"
fi
