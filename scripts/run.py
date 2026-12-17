#!/usr/bin/env python3
"""Runs tuning (training instances only) and then all experiments (held-out instances)."""
import argparse, csv, json, os, platform, re, subprocess, statistics as st
from pathlib import Path

os.chdir(Path(__file__).resolve().parent.parent)
p = argparse.ArgumentParser()
p.add_argument("--threads", type=int, default=8, help="maximum benchmark thread count (default: 8)")
p.add_argument("--quick", action="store_true", help="tiny smoke test, not for the paper")
a = p.parse_args()
ENV = dict(os.environ, OMP_PROC_BIND="close", OMP_PLACES="cores")
T = sorted({t for t in (1, 2, 4, 8, 16, 32, 64) if t <= a.threads} | {a.threads})
REPS = 5
scales = [10, 11] if a.quick else [17, 18, 19, 20, 21]
sizes = [10**4] if a.quick else [10**6, 10**7, 10**8]
graphs = [f"kron:{s}:{seed}" for s in scales for seed in (1, 2)]
graphs += [f"file:{f}" for f in sorted(Path("data").glob("*.txt"))]
dists = ["uniform", "skewed", "nearly", "dups"]

def run(cmd):
    return subprocess.run(cmd, capture_output=True, text=True, check=True, env=ENV).stdout

def bench(*args, **kw):
    cmd = ["build/bench", args[0]]
    for k, v in kw.items():
        cmd += [f"--{k}", str(v)]
    return [l.split(",") for l in run(cmd).split()]

def med(rows):
    return st.median(float(r[5]) for r in rows)

print(run(["build/bench", "test"]).strip())

# Tuning: training seeds (>=100) never appear in the evaluation
train_g = f"kron:{10 if a.quick else 18}:100"
train_n = 10**4 if a.quick else 10**7
ab = min(((x, y) for x in (4, 8, 15, 30, 64) for y in (8, 18, 32, 64)),
         key=lambda c: med(bench("bfs", graph=train_g, algo="do", threads=a.threads, reps=3, alpha=c[0], beta=c[1])))
cut = min((1024, 4096, 16384, 65536),
          key=lambda c: med(bench("sort", n=train_n, algo="merge", seed=100, threads=a.threads, reps=3, cutoff=c)))
over = min((8, 32, 128),
           key=lambda c: med(bench("sort", n=train_n, algo="sample", seed=100, threads=a.threads, reps=3, oversample=c)))
tuned = dict(alpha=ab[0], beta=ab[1], cutoff=cut, oversample=over)
print("tuned:", tuned)

out = open("results/raw.csv", "w", newline="")
w = csv.writer(out)
w.writerow("kind instance algo threads rep seconds work imbalance rss_kb".split())
def save(rows):
    w.writerows(rows); out.flush()

for t in T:
    save(bench("stream", threads=t, reps=REPS))

for g in graphs:
    print("BFS", g, flush=True)
    save(bench("bfs", graph=g, algo="seq", threads=1, reps=REPS))
    el = "build/tmp.el"
    source = run(["build/bench", "export", "--graph", g, "--out", el]).strip()
    for t in T:
        for algo in ("td", "td_static", "do", "do_static"):
            save(bench("bfs", graph=g, algo=algo, threads=t, reps=REPS, alpha=ab[0], beta=ab[1]))
        log = subprocess.run(["build/gap_bfs", "-f", el, "-s", "-r", source, "-n", str(REPS)],
                             capture_output=True, text=True, check=True, env=dict(ENV, OMP_NUM_THREADS=str(t))).stdout
        times = re.findall(r"Trial Time:\s+([\d.]+)", log)
        assert len(times) == REPS, log
        save([["bfs", g, "gap", t, i, x, "", "", ""] for i, x in enumerate(times)])
    check = subprocess.run(["build/gap_bfs", "-f", el, "-s", "-r", source, "-n", "1", "-v"],
                           capture_output=True, text=True, check=True, env=ENV).stdout
    assert "PASS" in check, "GAP verification failed"
    os.remove(el)

for n in sizes:
    for d in dists:
        for seed in (1, 2):
            print("sort", n, d, seed, flush=True)
            kw = dict(n=n, dist=d, seed=seed, reps=REPS, cutoff=cut, oversample=over)
            save(bench("sort", algo="std", threads=1, **kw))
            for t in T:
                for algo in ("merge", "merge_serialmerge", "sample", "gnu", "ips4o"):
                    save(bench("sort", algo=algo, threads=t, **kw))

cpu = run(["lscpu"]) if platform.system() == "Linux" else ""
json.dump({"tuned": tuned, "threads": T, "os": platform.platform(), "lscpu": cpu,
           "compiler": run(["g++", "--version"]).splitlines()[0], "flags": "-O3 -march=native -fopenmp",
           "quick": a.quick}, open("results/machine.json", "w"), indent=2)
print("done -> results/raw.csv")
