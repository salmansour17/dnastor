# EuroHPC scale-up plan (draft)

Owner: Adam Khoury. Target length: 1 to 2 pages. Every number marked **[update]** must be replaced
with the final campaign's value (`results/final/`) before submission; the formulas stay.

## 1. Why a larger system would help

dnastor's cost is dominated by decoding (99% of the run on SciTech, jobs 36771 to 36780). The first
runs measured about **13.7 to 19.6 core-seconds per MiB** of input with the naive repair search
(node fortran and node julia), and the dedup optimization cuts decoding by about 22% (laptop test;
E9 gives the cluster figure **[update]**). Decoding is independent per read, and the only
communication is two all-to-all exchanges, which took about 6.5% of the run at 32 ranks.

At that rate, decoding a realistic DNA archive is far beyond a teaching cluster:

| Archive | Core-hours (15 s per MiB **[update]**) |
|---|---|
| 1 GiB | 1,024 × 15 / 3600 ≈ 4.3 |
| 100 GiB | ≈ 427 |
| 1 TiB | ≈ 4,370 |

A EuroHPC system lets us (a) run the 100 GiB to 1 TiB scenarios at all, (b) test scaling past one
or two nodes, where the all-to-all shuffle is expected to become the limit, and (c) repeat the
sensitivity experiments (error rates, coverage) at archive scale.

## 2. Target system

A **CPU partition**: the workload is integer and table-lookup heavy (Galois-field arithmetic) with
branchy repair loops, which suits many-core CPUs. Candidates: **LUMI-C** (2 × AMD EPYC 7763,
128 cores per node) or **MareNostrum 5 GPP** (2 × Intel Xeon 8480+, 112 cores per node). Check the
node details in each system's user guide before the request. A GPU partition is only worth
requesting if the OpenACC experiment shows a gain **[update: E10/GPU outcome]**.

## 3. Resources

**Memory.** At coverage 10 the program holds about **120 MiB of read buffers per MiB of input**
(974 MiB peak for 8 MiB on one rank). A 1 TiB archive in one pass would need about 120 TiB of RAM,
which is roughly 480 nodes of 256 GB. Two changes make this practical, and the plan assumes them:
2-bit packing of reads (4× less) and decoding the archive in batches of, for example, 64 GiB.

**Nodes and run length (per 64 GiB batch, after 2-bit packing).**
- Read buffers: 64 × 1024 × 120 / 4 ≈ 1.9 TiB, so about **8 nodes** of 256 GB with headroom.
- Work: 64 × 1024 MiB × 15 s ≈ 273 core-hours; on 8 × 128 = 1,024 cores at 70% efficiency
  **[update from E3 weak scaling]**: about **23 minutes** per batch.

**Experiments.**

| Campaign | Runs | Node-hours |
|---|---|---|
| Strong scaling, 1 to 32 nodes, 64 GiB, 3 repetitions | 6 × 3 = 18 | ≈ 55 |
| Weak scaling, 8 GiB per node, 1 to 64 nodes, 3 repetitions | 7 × 3 = 21 | ≈ 145 |
| 1 TiB archive in 16 batches of 64 GiB, 2 repetitions | 32 | ≈ 100 |
| Sensitivity (error rate, coverage) at 8 nodes | 20 | ≈ 60 |
| **Total, with 25% margin for failed runs and debugging** | | **≈ 450 node-hours** |

Node-hours are runs × nodes × hours. At 70% efficiency one 64 GiB batch costs about 3 node-hours
whatever the node count, and one weak-scaling node-run of 8 GiB about 0.4 node-hours. All **[update]**
once E3 gives the multi-node efficiency.

## 4. Software

GCC 12 or newer, an MPI library with MPI-3 (OpenMPI or Cray MPICH), OpenMP, Python 3 with
matplotlib for the plots, and Slurm. No licensed software. The build is one `make hybrid`.

## 5. Expected scaling challenges

1. **All-to-all shuffle.** Every rank sends reads to every other rank. Its cost grows with the rank
   count and crosses the network once ranks span nodes; E4 measures this on two nodes **[update]**.
   Remedies: hierarchical exchange per node, or assigning reads to ranks without a full shuffle.
2. **32-bit MPI counts** limit one exchange to 2 GiB per rank; batching keeps blocks below that.
3. **Load imbalance** between ranks from unevenly damaged reads (max/mean decode time was 1.02 at
   32 ranks; check again at scale).
4. **I/O**: gathering output on one rank cannot scale; E10 decides between collective and
   independent MPI-IO **[update]**.
5. **Serial steps** that do not shrink with more cores (the vote and sort, about 4% at 32 threads).

## 6. Support we would need

Advice on the MPI library and process placement for all-to-all traffic, the parallel file system
settings (striping) for the archive files, and access to a profiler that works with MPI at scale.

## 7. Resource request

**About 450 node-hours** on a CPU partition, plus about 20 GPU node-hours only if the GPU
experiment justifies it. **[update with the final figures]**
