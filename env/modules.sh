# Toolchain for every build and run. Change it here only.
# The module name below is the one from the course instructions; check it on
# SciTech with `module avail OpenMPI` and update this line if it differs.
module purge 2>/dev/null || true
module load OpenMPI/4.1.5-GCC-12.3.0
