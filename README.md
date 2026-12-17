# ParallelForge: Parallel BFS and Sorting on Multicore Processors

Experimental algorithmics study for **Introduction to Algorithms (Topic 19)** comparing parallel Breadth-First Search (BFS) and parallel sorting implementations against established libraries on an 8-core multicore processor.

* **Repository:** https://github.com/omar-elsayed1/parallel-bfs-sorting-multicore
* **Paper PDF:** `paper/How_Close_to_Linear__Parallel_BFS_and_Sorting_on_Multicore_Processors.pdf`
* **Paper Source:** `paper/main.tex` (LIPIcs `lipics-v2021` format)
* **Results & Plots:** `results/`

## Team ParallelForge & Contributions
* **Omar Elsayed Mokhtar Soliman** (Team Leader) — Ran all experiments, maintained the repository, and coordinated the project.
* **Ziad Mohamed Ramadan Abdelhady** — Reviewed and tested the BFS implementations and wrote the BFS sections.
* **Karim Ashraf Elsayed Elmetwally** — Reviewed and tested the sorting implementations and wrote the sorting sections.
* **Mohamed Ibrahim Mostafa Mohamed Selim** — Reviewed the benchmarking and statistical analysis code and wrote the experimental setup and results sections.
* **Mohamed Yehia Zakaria Mohamed Zayed** — Reviewed related work, verified references, and wrote the related work and case analysis.

## Repository Structure
* `src/` — C++17 implementations (`bfs.hpp`, `sort.hpp`, `graph.hpp`, `bench.cpp`).
* `scripts/` — Setup, benchmark runner, and statistical analysis scripts (`setup.sh`, `run.py`, `analyze.py`).
* `results/` — Raw measurements (`raw.csv`, `summary.csv`), machine specs (`machine.json`), LaTeX tables (`.tex`), and plots (`.pdf`).
* `paper/` — Final compiled PDF, LaTeX source (`main.tex`), bibliography (`refs.bib`), and LIPIcs class assets.
* `run_all.sh` — Single-command script to set up dependencies, run benchmarks, and regenerate all tables and plots.
* `requirements.txt` — Python dependencies (`numpy`, `pandas`, `scipy`, `matplotlib`, `jinja2`).

## Reproducing the Experiments
Tested on Ubuntu under WSL2 (`g++ 15.2.0`, `-O3 -march=native -fopenmp`), 16 GB RAM recommended.

```bash
sudo apt install g++ git curl libtbb-dev python3-pip
pip install -r requirements.txt
./run_all.sh --threads 8
```

For a quick smoke test (not used for the paper):
```bash
SKIP_DATA=1 bash scripts/setup.sh && python3 scripts/run.py --quick --threads 2 && python3 scripts/analyze.py
```

## Platform Summary
* **CPU:** AMD Ryzen 7 7435HS (8 cores, 16 hardware threads; 16 MiB shared L3 cache)
* **OS:** Linux (WSL2)
* **Compiler & Flags:** `g++ 15.2.0` with `-O3 -march=native -fopenmp`
* **Tuned Parameters:** `alpha = 64`, `beta = 8`, `cutoff = 65536`, `oversample = 128`
