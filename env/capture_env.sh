#!/bin/bash
# Print everything needed to reproduce a run. Slurm jobs save this to
# results/logs/env_<jobid>.txt automatically.
echo "date:      $(date -Iseconds)"
echo "host:      $(hostname)"
echo "commit:    $(git rev-parse HEAD 2>/dev/null || echo unknown) $(git diff --quiet 2>/dev/null || echo '(uncommitted changes)')"
echo "job:       ${SLURM_JOB_ID:-none} nodes=${SLURM_JOB_NODELIST:-none} partition=${SLURM_JOB_PARTITION:-none}"
echo
echo "== modules"; module list 2>&1
echo "== gcc";     gcc --version 2>&1 | head -1
echo "== mpicc";   mpicc --version 2>&1 | head -1
echo "== mpi";     (ompi_info --version 2>/dev/null || mpirun --version 2>/dev/null) | head -2
echo "== make";    make -s flags 2>/dev/null
echo "== cpu";     lscpu 2>/dev/null | grep -E 'Model name|^CPU\(s\)|Socket|Core|Thread|NUMA node\(s\)|L3'
echo "== memory";  free -g 2>/dev/null | head -2
echo "== environment"; env | grep -E '^(OMP_|SLURM_CPUS|SLURM_NTASKS|SLURM_NNODES)' | sort
