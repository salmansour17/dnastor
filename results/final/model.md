# Performance models

Speedups are medians of 3 repetitions from the final campaign. f is fitted by least squares.

## Amdahl: E2b OpenMP, one thread per physical core

Fitted serial fraction **f = 0.40%**, so the speedup limit is 1/f = **249x**.

| p | measured S | Amdahl S | efficiency | Karp-Flatt e |
|---|---|---|---|---|
| 1 | 1.00 | 1.00 | 100% | n/a |
| 2 | 1.99 | 1.99 | 100% | 0.46% |
| 4 | 3.95 | 3.95 | 99% | 0.44% |
| 8 | 7.79 | 7.78 | 97% | 0.38% |
| 16 | 15.16 | 15.09 | 95% | 0.37% |
| 32 | 28.44 | 28.46 | 89% | 0.40% |

## Amdahl: E2b MPI, one rank per physical core

Fitted serial fraction **f = 0.15%**, so the speedup limit is 1/f = **685x**.

| p | measured S | Amdahl S | efficiency | Karp-Flatt e |
|---|---|---|---|---|
| 1 | 1.00 | 1.00 | 100% | n/a |
| 2 | 1.98 | 2.00 | 99% | 1.14% |
| 4 | 3.95 | 3.98 | 99% | 0.44% |
| 8 | 7.76 | 7.92 | 97% | 0.44% |
| 16 | 15.47 | 15.66 | 97% | 0.23% |
| 32 | 30.67 | 30.61 | 96% | 0.14% |

## Amdahl: E2 MPI, hardware threads, up to 64 ranks on 2 nodes

Fitted serial fraction **f = 1.33%**, so the speedup limit is 1/f = **75x**.

| p | measured S | Amdahl S | efficiency | Karp-Flatt e |
|---|---|---|---|---|
| 1 | 1.00 | 1.00 | 100% | n/a |
| 2 | 1.28 | 1.97 | 64% | 56.24% |
| 4 | 2.80 | 3.85 | 70% | 14.31% |
| 8 | 5.07 | 7.32 | 63% | 8.26% |
| 16 | 11.05 | 13.33 | 69% | 2.99% |
| 32 | 19.63 | 22.63 | 61% | 2.03% |
| 64 | 36.43 | 34.76 | 57% | 1.20% |

## Gustafson: E3 weak scaling, 1 MiB per rank

Fitted serial fraction over all points: f = 42.1%. This fit is distorted: E3 ran one rank
per hardware thread, so from 1 to 2 ranks both ranks share one physical core (about 1.4x, not 2x).
Measured against 2 ranks instead (last column), weak scaling is close to ideal up to 32 ranks on one
node; at 64 ranks on 2 nodes the all-to-all exchange over the network costs about 9%.

| p | time (s) | scaled speedup | Gustafson | weak efficiency vs 1 | vs 2 ranks |
|---|---|---|---|---|---|
| 1 | 10.38 | 1.0 | 1.0 | 100% | n/a |
| 2 | 16.42 | 1.3 | 1.6 | 63% | 100% |
| 4 | 15.18 | 2.7 | 2.7 | 68% | 108% |
| 8 | 16.66 | 5.0 | 5.1 | 62% | 99% |
| 16 | 15.23 | 10.9 | 9.7 | 68% | 108% |
| 32 | 17.08 | 19.5 | 19.0 | 61% | 96% |
| 64 | 17.98 | 37.0 | 37.5 | 58% | 91% |

