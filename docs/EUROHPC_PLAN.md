# EuroHPC scale-up plan

Group 4 (dnastor). All measured figures come from our final campaign on the SciTech cluster (`results/final/` in the repository).

## 1. Why a larger system would help

dnastor reads back a DNA archive: it decodes millions of noisy reads with Reed-Solomon error
correction and repairs reads with an inserted or deleted base. After our two optimizations one core
decodes about **6.45 core-seconds per MiB** of archived data (E12: 12.89 s for 2 MiB), and decoding is
98% of the run. Real archives are far larger than our tests:

| Archive | Core-hours to decode |
|---|---|
| 1 GiB | about 2 |
| 100 GiB | about 183 |
| 1 TiB | about 1,880 |

The work per read is independent and our scaling is close to ideal within a node (96% MPI efficiency
on 32 physical cores, serial fraction 0.15% by an Amdahl fit), so the job maps well onto many nodes.
On SciTech the student quota stopped us at 64 ranks on 2 nodes, exactly where the network cost of
the all-to-all exchange becomes visible. A EuroHPC system would let us (a) decode 100 GiB to 1 TiB
archives, (b) measure scaling from 1 to 32+ nodes on a fast interconnect, and (c) repeat the
error-rate and coverage studies at archive scale.

## 2. Target system

A **CPU partition** such as **LUMI-C** (2 × AMD EPYC 7763, 128 cores per node) or **MareNostrum 5 GPP**
(2 × Intel Xeon 8480+, 112 cores per node); node details to be confirmed in each user guide. The
workload is integer table look-ups with branchy repair loops, which suits many-core CPUs: our
per-core efficiency stayed above 89% on AMD EPYC nodes. GPU time is requested only for a short follow-up
of our CUDA experiment (E13).

## 3. Resources

**Memory.** At coverage 10 the program holds about **122 MiB of read buffers per MiB of input**
(978 MiB on one rank for 8 MiB). A 1 TiB archive in one pass would need about 120 TiB of RAM, so we
plan two changes: store reads at 2 bits per base (4× less memory and MPI traffic) and decode the
archive in batches of 64 GiB. One batch then needs about 1.9 TiB, i.e. **8 nodes** of 256 GB.

**Run length.** One 64 GiB batch is about 117 core-hours of work: on 8 × 128 = 1,024 cores at 80%
efficiency, about **9 minutes**, or about 1.15 node-hours.

| Campaign | Runs | Node-hours |
|---|---|---|
| Strong scaling, 1 to 32 nodes, one 64 GiB batch, 3 repetitions (70% efficiency assumed at scale) | 18 | about 24 |
| Weak scaling, 8 GiB per node, 1 to 64 nodes, 3 repetitions | 21 | about 55 |
| 1 TiB archive in 16 batches of 64 GiB, 2 repetitions | 32 | about 37 |
| Sensitivity (error rates, coverage) on 8 nodes | 20 | about 23 |
| **Total with 25% margin for failed runs and debugging** | | **about 175** |

Node-hours = runs × nodes × hours per run.

## 4. Software

GCC 12 or newer, an MPI-3 library (OpenMPI or Cray MPICH), OpenMP, Slurm, Python 3 with matplotlib
for the plots, and optionally CUDA 12 for the GPU follow-up. No licensed software. The whole campaign
is one command (`bash slurm/submit_all.sh`), and every run records its environment.

## 5. Expected scaling challenges

1. **All-to-all exchange over the network.** On SciTech, splitting 32 ranks over two nodes cost 41%
   (E4: 3.87 s vs 5.46 s) and at 64 ranks the exchange grew from 0.67 s to 3.17 s (E3), on a TCP
   transport. A fast interconnect (Slingshot, InfiniBand) should shrink this; if not, a hierarchical
   exchange (within the node first, then between nodes) is the fix.
2. **32-bit MPI counts** limit one exchange to 2 GiB per rank; batching keeps blocks below that.
3. **Load balance:** max/mean decode time was 1.02 at 32 ranks and 1.09 at 64; to check at scale.
4. **I/O:** on SciTech every write method was limited by the shared file system (210 to 360 MiB/s,
   E10). On a parallel file system (Lustre) collective MPI-IO with striping should pay off.
5. **Serial steps** that do not shrink with more cores, mainly the per-rank vote (about 0.1 s).

## 6. Support we would need

Advice on process placement and MPI settings for all-to-all traffic on the target interconnect,
Lustre striping for the archive files, and an MPI-aware profiler (perf was not available on SciTech).

## 7. Resource request

**About 175 CPU node-hours** on a partition such as LUMI-C or MareNostrum 5 GPP, plus about
10 GPU node-hours for the GPU follow-up.
