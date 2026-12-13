# Sourced by every job script: environment, thread pinning, repetitions,
# and an environment snapshot for reproducibility.
cd "${SLURM_SUBMIT_DIR:-$(pwd)}"
source env/modules.sh            # before set -u: module scripts use unset variables
set -euo pipefail
export OMP_PLACES=cores
export OMP_PROC_BIND=close
# OpenMPI transport for SciTech, as recommended by the cluster administrator:
# avoids segmentation faults when MPI ranks span more than one node.
export OMPI_MCA_pml=ob1
export OMPI_MCA_btl=self,vader,tcp
REPS=${REPS:-3}
# CSV results go to $RES. The final campaign keeps them apart from the first
# runs in results/ (whose CSVs have one column fewer). Override with RESULTS=...
RES=${RESULTS:-results/final}
mkdir -p results/logs "$RES"
bash env/capture_env.sh > "results/logs/env_${SLURM_JOB_ID:-local}.txt" 2>&1 || true
echo "job ${SLURM_JOB_ID:-local} on ${SLURM_JOB_NODELIST:-$(hostname)}, REPS=$REPS, results in $RES"
