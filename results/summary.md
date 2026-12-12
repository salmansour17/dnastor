| Experiment | Input | Resources | Time (median) | Notes | Reps |
|---|---|---|---|---|---|
| E1 serial | 1 MiB | 1 core | 19.36 s | decode 99% of time | 1 |
| E1 serial | 2 MiB | 1 core | 39.10 s | decode 99% of time | 1 |
| E1 serial | 4 MiB | 1 core | 78.59 s | decode 99% of time | 1 |
| E2 OpenMP strong scaling | 4 MiB | 1 | 68.52 s | speedup 1.0, efficiency 100%, imbalance 1.00 | 1 |
| E2 OpenMP strong scaling | 4 MiB | 2 | 48.05 s | speedup 1.4, efficiency 71%, imbalance 1.00 | 1 |
| E2 OpenMP strong scaling | 4 MiB | 4 | 24.26 s | speedup 2.8, efficiency 71%, imbalance 1.00 | 1 |
| E2 OpenMP strong scaling | 4 MiB | 8 | 12.21 s | speedup 5.6, efficiency 70%, imbalance 1.00 | 1 |
| E2 OpenMP strong scaling | 4 MiB | 16 | 6.21 s | speedup 11.0, efficiency 69%, imbalance 1.00 | 1 |
| E2 OpenMP strong scaling | 4 MiB | 32 | 3.27 s | speedup 20.9, efficiency 65%, imbalance 1.00 | 1 |
| E2 MPI strong scaling | 8 MiB | 1 | 109.34 s | speedup 1.0, efficiency 100%, imbalance 1.00 | 1 |
| E2 MPI strong scaling | 8 MiB | 2 | 78.40 s | speedup 1.4, efficiency 70%, imbalance 1.00 | 1 |
| E2 MPI strong scaling | 8 MiB | 4 | 39.36 s | speedup 2.8, efficiency 69%, imbalance 1.00 | 1 |
| E2 MPI strong scaling | 8 MiB | 8 | 19.70 s | speedup 5.6, efficiency 69%, imbalance 1.01 | 1 |
| E2 MPI strong scaling | 8 MiB | 16 | 9.92 s | speedup 11.0, efficiency 69%, imbalance 1.01 | 1 |
| E2 MPI strong scaling | 8 MiB | 32 | 5.05 s | speedup 21.6, efficiency 68%, imbalance 1.02 | 1 |
| E8 OpenMP schedule | 4 MiB | dynamic:1 | 6.15 s | decode 5.93 s | 1 |
| E8 OpenMP schedule | 4 MiB | dynamic:1024 | 6.14 s | decode 5.92 s | 1 |
| E8 OpenMP schedule | 4 MiB | dynamic:64 | 6.13 s | decode 5.91 s | 1 |
| E8 OpenMP schedule | 4 MiB | guided:1 | 6.12 s | decode 5.90 s | 1 |
| E8 OpenMP schedule | 4 MiB | static:0 | 6.22 s | decode 6.00 s | 1 |
| E8 OpenMP schedule | 4 MiB | static:1 | 6.20 s | decode 5.99 s | 1 |
