| Experiment | Input | Resources | Time (median) | Notes | Reps |
|---|---|---|---|---|---|
| E1 serial | 1 MiB | 1 core | 10.36 s | decode 98% of time | 3 |
| E1 serial | 2 MiB | 1 core | 20.91 s | decode 98% of time | 3 |
| E1 serial | 4 MiB | 1 core | 41.99 s | decode 98% of time | 3 |
| E2 OpenMP strong scaling | 4 MiB | 1 | 42.09 s | speedup 1.0, efficiency 100%, imbalance 1.00 | 3 |
| E2 OpenMP strong scaling | 4 MiB | 2 | 29.74 s | speedup 1.4, efficiency 71%, imbalance 1.00 | 3 |
| E2 OpenMP strong scaling | 4 MiB | 4 | 14.93 s | speedup 2.8, efficiency 70%, imbalance 1.00 | 3 |
| E2 OpenMP strong scaling | 4 MiB | 8 | 7.57 s | speedup 5.6, efficiency 70%, imbalance 1.00 | 3 |
| E2 OpenMP strong scaling | 4 MiB | 16 | 3.87 s | speedup 10.9, efficiency 68%, imbalance 1.00 | 3 |
| E2 OpenMP strong scaling | 4 MiB | 32 | 2.03 s | speedup 20.7, efficiency 65%, imbalance 1.00 | 3 |
| E2 MPI strong scaling | 8 MiB | 1 | 84.50 s | speedup 1.0, efficiency 100%, imbalance 1.00 | 3 |
| E2 MPI strong scaling | 8 MiB | 2 | 66.01 s | speedup 1.3, efficiency 64%, imbalance 1.00 | 3 |
| E2 MPI strong scaling | 8 MiB | 4 | 30.20 s | speedup 2.8, efficiency 70%, imbalance 1.00 | 3 |
| E2 MPI strong scaling | 8 MiB | 8 | 16.67 s | speedup 5.1, efficiency 63%, imbalance 1.01 | 3 |
| E2 MPI strong scaling | 8 MiB | 16 | 7.65 s | speedup 11.0, efficiency 69%, imbalance 1.01 | 3 |
| E2 MPI strong scaling | 8 MiB | 32 | 4.30 s | speedup 19.6, efficiency 61%, imbalance 1.02 | 3 |
| E2 MPI strong scaling | 8 MiB | 64 | 2.32 s | speedup 36.4, efficiency 57%, imbalance 1.09 | 3 |
| E4 one vs two nodes | 8 MiB | e4-1node-32pn | 3.87 s | decode 3.73 s | 3 |
| E4 one vs two nodes | 8 MiB | e4-2node-16pn | 5.46 s | decode 4.09 s | 3 |
| E5 ranks x threads | 8 MiB | e5-16x4-static | 2.44 s | decode 2.10 s | 3 |
| E5 ranks x threads | 8 MiB | e5-2x32-static | 2.77 s | decode 2.12 s | 3 |
| E5 ranks x threads | 8 MiB | e5-32x2-static | 3.45 s | decode 2.09 s | 3 |
| E5 ranks x threads | 8 MiB | e5-4x16-static | 2.49 s | decode 2.11 s | 3 |
| E5 ranks x threads | 8 MiB | e5-64x1-static | 2.33 s | decode 2.11 s | 3 |
| E5 ranks x threads | 8 MiB | e5-8x8-static | 2.40 s | decode 2.12 s | 3 |
| E8 OpenMP schedule | 4 MiB | dynamic:1 | 3.86 s | decode 3.67 s | 3 |
| E8 OpenMP schedule | 4 MiB | dynamic:1024 | 3.85 s | decode 3.67 s | 3 |
| E8 OpenMP schedule | 4 MiB | dynamic:64 | 3.84 s | decode 3.65 s | 3 |
| E8 OpenMP schedule | 4 MiB | guided:1 | 3.84 s | decode 3.65 s | 3 |
| E8 OpenMP schedule | 4 MiB | static:0 | 3.88 s | decode 3.68 s | 3 |
| E8 OpenMP schedule | 4 MiB | static:1 | 3.91 s | decode 3.71 s | 3 |
| E2b OpenMP, one thread per core | 4 MiB | 1 | 42.05 s | speedup 1.0, efficiency 100%, imbalance 1.00 | 3 |
| E2b OpenMP, one thread per core | 4 MiB | 2 | 21.12 s | speedup 2.0, efficiency 100%, imbalance 1.00 | 3 |
| E2b OpenMP, one thread per core | 4 MiB | 4 | 10.65 s | speedup 3.9, efficiency 99%, imbalance 1.00 | 3 |
| E2b OpenMP, one thread per core | 4 MiB | 8 | 5.40 s | speedup 7.8, efficiency 97%, imbalance 1.00 | 3 |
| E2b OpenMP, one thread per core | 4 MiB | 16 | 2.77 s | speedup 15.2, efficiency 95%, imbalance 1.00 | 3 |
| E2b OpenMP, one thread per core | 4 MiB | 32 | 1.48 s | speedup 28.4, efficiency 89%, imbalance 1.00 | 3 |
| E2b MPI, one rank per core | 8 MiB | 1 | 84.46 s | speedup 1.0, efficiency 100%, imbalance 1.00 | 3 |
| E2b MPI, one rank per core | 8 MiB | 2 | 42.71 s | speedup 2.0, efficiency 99%, imbalance 1.00 | 3 |
| E2b MPI, one rank per core | 8 MiB | 4 | 21.39 s | speedup 3.9, efficiency 99%, imbalance 1.00 | 3 |
| E2b MPI, one rank per core | 8 MiB | 8 | 10.89 s | speedup 7.8, efficiency 97%, imbalance 1.02 | 3 |
| E2b MPI, one rank per core | 8 MiB | 16 | 5.46 s | speedup 15.5, efficiency 97%, imbalance 1.02 | 3 |
| E2b MPI, one rank per core | 8 MiB | 32 | 2.75 s | speedup 30.7, efficiency 96%, imbalance 1.03 | 3 |
| E9 optimization (serial) | 2 MiB | naive vs dedup | 26.97 s vs 20.87 s | decode 23% faster, 23% fewer decodes, same output: yes | 3 |
| E9 optimization (omp16) | 8 MiB | naive vs dedup | 9.84 s vs 7.69 s | decode 23% faster, 24% fewer decodes, same output: yes | 3 |
| E12 ladder (serial) | 2 MiB | original | 32.05 s | 1.00x vs original, decode 31.28 s, same output: yes | 3 |
| E12 ladder (serial) | 2 MiB | + dedup repair | 25.02 s | 1.28x vs original, decode 24.21 s, same output: yes | 3 |
| E12 ladder (serial) | 2 MiB | + product table | 12.89 s | 2.49x vs original, decode 12.21 s, same output: yes | 3 |
| E12 ladder (omp16) | 8 MiB | original | 10.06 s | 1.00x vs original, decode 9.28 s, same output: yes | 3 |
| E12 ladder (omp16) | 8 MiB | + dedup repair | 8.03 s | 1.25x vs original, decode 7.43 s, same output: yes | 3 |
| E12 ladder (omp16) | 8 MiB | + product table | 4.76 s | 2.11x vs original, decode 3.98 s, same output: yes | 3 |
| E13 GPU | 1 MiB | e13-cpu1-1MiB | 5.57 s | decode 5.39 s | 6 |
| E13 GPU | 1 MiB | e13-cpu8-1MiB | 0.76 s | decode 0.71 s | 6 |
| E13 GPU | 4 MiB | e13-cpu8-4MiB | 3.07 s | decode 2.87 s | 6 |
| E13 GPU | 8 MiB | e13-cpu8-8MiB | 6.15 s | decode 5.74 s | 6 |
| E13 GPU | 1 MiB | e13-gpu-1MiB | 0.50 s | decode 0.32 s, same output as CPU: yes | 6 |
| E13 GPU | 4 MiB | e13-gpu-4MiB | 1.41 s | decode 0.66 s, same output as CPU: yes | 6 |
| E13 GPU | 8 MiB | e13-gpu-8MiB | 2.69 s | decode 1.19 s, same output as CPU: yes | 6 |
| E10 output write | 256 MiB | collective, 4 rank(s) | n/a | 249 MiB/s | 3 |
| E10 output write | 256 MiB | collective, 16 rank(s) | n/a | 273 MiB/s | 3 |
| E10 output write | 256 MiB | collective, 32 rank(s) | n/a | 240 MiB/s | 3 |
| E10 output write | 256 MiB | collective, 64 rank(s) | n/a | 250 MiB/s | 3 |
| E10 output write | 256 MiB | independent, 4 rank(s) | n/a | 225 MiB/s | 3 |
| E10 output write | 256 MiB | independent, 16 rank(s) | n/a | 253 MiB/s | 3 |
| E10 output write | 256 MiB | independent, 32 rank(s) | n/a | 239 MiB/s | 3 |
| E10 output write | 256 MiB | independent, 64 rank(s) | n/a | 307 MiB/s | 3 |
| E10 output write | 256 MiB | gather, 4 rank(s) | n/a | 269 MiB/s | 3 |
| E10 output write | 256 MiB | gather, 16 rank(s) | n/a | 179 MiB/s | 3 |
| E10 output write | 256 MiB | gather, 32 rank(s) | n/a | 314 MiB/s | 3 |
| E10 output write | 256 MiB | gather, 64 rank(s) | n/a | 235 MiB/s | 3 |
| E10 output write | 256 MiB | posix, 1 rank(s) | n/a | 325 MiB/s | 3 |
| E10 output write | 1024 MiB | collective, 4 rank(s) | n/a | 310 MiB/s | 3 |
| E10 output write | 1024 MiB | collective, 16 rank(s) | n/a | 360 MiB/s | 3 |
| E10 output write | 1024 MiB | collective, 32 rank(s) | n/a | 334 MiB/s | 3 |
| E10 output write | 1024 MiB | collective, 64 rank(s) | n/a | 245 MiB/s | 3 |
| E10 output write | 1024 MiB | independent, 4 rank(s) | n/a | 345 MiB/s | 3 |
| E10 output write | 1024 MiB | independent, 16 rank(s) | n/a | 591 MiB/s | 3 |
| E10 output write | 1024 MiB | independent, 32 rank(s) | n/a | 291 MiB/s | 3 |
| E10 output write | 1024 MiB | independent, 64 rank(s) | n/a | 264 MiB/s | 3 |
| E10 output write | 1024 MiB | gather, 4 rank(s) | n/a | 217 MiB/s | 3 |
| E10 output write | 1024 MiB | gather, 16 rank(s) | n/a | 212 MiB/s | 3 |
| E10 output write | 1024 MiB | gather, 32 rank(s) | n/a | 218 MiB/s | 3 |
| E10 output write | 1024 MiB | gather, 64 rank(s) | n/a | 216 MiB/s | 3 |
| E10 output write | 1024 MiB | posix, 1 rank(s) | n/a | 261 MiB/s | 3 |
