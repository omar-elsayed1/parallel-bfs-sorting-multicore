# ParallelForge: Parallel BFS and Sorting on Multicore Processors

Experimental algorithmics study for **Introduction to Algorithms (Topic 19)** comparing parallel Breadth-First Search (BFS) and parallel sorting implementations against established libraries on an 8-core multicore processor.

* **Repository:** https://github.com/omar-elsayed1/parallel-bfs-sorting-multicore
* **Paper PDF:** `paper/How_Close_to_Linear__Parallel_BFS_and_Sorting_on_Multicore_Processors.pdf`
* **Paper source:** `paper/main.tex` (LIPIcs `lipics-v2021` format)
* **Results and plots:** `results/`

## Team ParallelForge & Contributions

* **Omar Elsayed Mokhtar Soliman** (Team Leader) — Ran all experiments, maintained the repository, and coordinated the project.
* **Ziad Mohamed Ramadan Abdelhady** — Reviewed and tested the BFS implementations and wrote the BFS sections.
* **Karim Ashraf Elsayed Elmetwally** — Reviewed and tested the sorting implementations and wrote the sorting sections.
* **Mohamed Ibrahim Mostafa Mohamed Selim** — Reviewed the benchmarking and statistical analysis code and wrote the experimental setup and results sections.
* **Mohamed Yehia Zakaria Mohamed Zayed** — Reviewed related work, verified references, and wrote the related work and case analysis.

## Repository Structure

* `src/` — C++17 implementations and benchmark entry point (`bfs.hpp`, `sort.hpp`, `graph.hpp`, `bench.cpp`).
* `scripts/` — Dependency/data setup, benchmark runner, and results analysis (`setup.sh`, `run.py`, `analyze.py`).
* `results/` — Raw and summarized measurements, machine details, generated LaTeX tables, and plots.
* `paper/` — LaTeX source, bibliography, LIPIcs class/assets, paper build Makefile, and the supplied PDF.
* `run_all.sh` — Sets up dependencies and data, runs the benchmark suite, and regenerates results.
* `requirements.txt` — Python packages used by the results analysis script.

## Prerequisites

The setup and benchmarks target Linux and require a C++17 compiler with OpenMP, Git, curl, gzip, and TBB development libraries. On Ubuntu or Debian:

```bash
sudo apt update
sudo apt install g++ git curl gzip libtbb-dev python3 python3-venv
```

Python analysis dependencies are NumPy, pandas, SciPy, and Matplotlib. Create and activate an isolated environment, then install them:

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r requirements.txt
```

The reported experiments used Ubuntu under WSL2 with `g++ 15.2.0` and `-O3 -march=native -fopenmp`; 16 GB RAM is recommended.

## Setup and Build

From the repository root, build the benchmark and comparison programs. This setup skips downloading SNAP graph inputs, which are only needed for the complete benchmark run:

```bash
SKIP_DATA=1 bash scripts/setup.sh
```

The script checks out pinned GAP Benchmark Suite and IPS⁴o revisions into `third_party/` and builds `build/bench` and `build/gap_bfs`. To also download the SNAP graph inputs needed for the full experiments, run `bash scripts/setup.sh` instead.

## Testing

After setup, run the available correctness tests:

```bash
build/bench test
```

The tests compare our BFS variants with sequential BFS on 20 generated Kronecker graphs at 1, 2, 4, and 8 threads, across the tested direction/scheduling settings and switching thresholds. They also compare merge sort, merge sort with sequential merging, sample sort, IPS⁴o, and GNU parallel sort with `std::sort` for four input distributions and sizes from empty through 100,003 elements. GAP BFS is checked against the reference BFS by the benchmark runner before any measurements are taken.

## Benchmark Execution

Run the complete experiment and regenerate the measurements and analysis outputs with:

```bash
source .venv/bin/activate
./run_all.sh
```

The runner's default maximum thread count is **8**, producing the paper's 1-, 2-, 4-, and 8-thread configurations. You can explicitly set a different maximum, for example:

```bash
source .venv/bin/activate
./run_all.sh --threads 4
```

The full benchmark can take considerable time. By default, it replaces `results/raw.csv` and `results/machine.json`. To preserve existing results, write to a separate directory:

    source .venv/bin/activate
    python scripts/run.py --threads 8 --output-dir /tmp/parallelforge-full
    python scripts/analyze.py --input /tmp/parallelforge-full/raw.csv --output-dir /tmp/parallelforge-full-analysis

### Smoke Test

A smaller smoke run checks the pipeline with two threads and keeps its outputs separate from `results/`:

    source .venv/bin/activate
    SKIP_DATA=1 bash scripts/setup.sh
    python scripts/run.py --quick --threads 2 --output-dir /tmp/parallelforge-smoke
    python scripts/analyze.py --input /tmp/parallelforge-smoke/raw.csv --output-dir /tmp/parallelforge-smoke-analysis

## Results Analysis

To regenerate the tables, plots, summary CSV, and Wilcoxon analysis from the current `results/raw.csv` without running benchmarks:

```bash
source .venv/bin/activate
python scripts/analyze.py
```

### Full Benchmark Snapshot (17 December 2026)

The benchmark data and generated analysis used by the current paper are preserved in `results/full-run-2026-12-17/`. This snapshot contains `raw.csv`, `machine.json`, the summary, statistical tables, and plots. To regenerate its analysis without overwriting the snapshot:

```bash
python scripts/analyze.py --input results/full-run-2026-12-17/raw.csv --output-dir /tmp/parallelforge-reanalysis
```

The paper source reads the preserved snapshot directly.

## Paper Compilation

Paper compilation requires `latexmk`, pdfLaTeX, BibTeX, and the TeX Live packages used by the LIPIcs class. On Ubuntu or Debian, install:

```bash
sudo apt install latexmk texlive-latex-extra texlive-fonts-extra texlive-bibtex-extra
```

Compile from the repository root with:

```bash
make -C paper
```

The Makefile builds `paper/main.pdf`; it runs LaTeX from `paper/`, where the class assets and `refs.bib` are located. The source uses result paths relative to that directory (`../results/`) and `\bibliography{refs}`. The checked-in paper PDF is retained separately and is not overwritten. To remove generated LaTeX build files:

```bash
make -C paper clean
```

## Platform Summary

* **CPU:** AMD Ryzen 7 7435HS (8 cores, 16 hardware threads; 16 MiB shared L3 cache)
* **OS:** Linux (WSL2)
* **Compiler & flags:** `g++ 15.2.0` with `-O3 -march=native -fopenmp`
* **Tuned parameters:** Recorded in `machine.json` inside the selected benchmark output directory; values depend on the tuning procedure and machine.

## Results and benchmark snapshots

The paper tables, figures, and numerical claims use the frozen benchmark snapshot in `results/full-run-2026-12-17/`. Files directly under `results/` belong to a separate working benchmark run and are not the source of the paper reported results.

To re-analyze the paper snapshot without overwriting it, run:

    python scripts/analyze.py --input results/full-run-2026-12-17/raw.csv --output-dir /tmp/parallelforge-reanalysis
