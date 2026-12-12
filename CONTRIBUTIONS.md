# Contributions

Group 4. Each member owns one part of the project; the git history shows who committed what.
Add anything you did outside the repository (writing, figures, presenting) to your own line.

| Member | Owned part | In the repository |
|---|---|---|
| **Salma Alnsour** | Project lead, design, integration, report editor, presentations | Initial design and implementation of dnastor (pipeline, Reed-Solomon codec, channel, MPI + OpenMP), Slurm scripts and plan; README, REPRODUCE, report outline |
| **Sanad Albilleh** | Reed-Solomon codec and correctness | Fix for labels that broke the results CSV; unit test proving the optimized repair gives the same result as the naive one; end-to-end checks of repair modes and of the output file for every I/O mode |
| **Lama Moucattash** | Error model, cluster runs, literature | First SciTech runs (jobs 36770 to 36780) and their results; error model documentation; DNA vs tape vs disk comparison |
| **Adam Khoury** | MPI layer, I/O, EuroHPC plan | MPI-IO write modes and the I/O benchmark; E10 and E2b experiments; one-node handling of E4; EuroHPC scale-up plan |
| **Issam Arida** | OpenMP, profiling, optimization | Dedup indel-repair search (about 23% fewer decodes, same output); E9 optimization and E11 profiling experiments; gprof build |
| **Habib Rahhal** | Slurm experiments, automation, plots | Configurable results folder; one-command final campaign; plots for E2b, E9 and E10; technology matrix |
