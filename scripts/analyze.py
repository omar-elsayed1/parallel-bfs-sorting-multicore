#!/usr/bin/env python3
"""results/raw.csv -> tables (.tex), plots (.pdf) and Wilcoxon p-values in results/."""
import argparse
import os
from pathlib import Path
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np, pandas as pd
from scipy.stats import wilcoxon

ROOT = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser(description="Analyze ParallelForge benchmark results.")
parser.add_argument("--input", default=str(ROOT / "results" / "raw.csv"),
                    help="input benchmark CSV")
parser.add_argument("--output-dir", default=str(ROOT / "results"),
                    help="directory for generated analysis files")
args = parser.parse_args()

input_path = Path(args.input).resolve()
output_dir = Path(args.output_dir).resolve()
output_dir.mkdir(parents=True, exist_ok=True)

raw = pd.read_csv(input_path)
os.chdir(output_dir)
key = ["kind", "instance", "algo", "threads"]
g = raw.groupby(key)
m = g[["seconds", "work", "imbalance", "rss_kb"]].median()
m["q1"] = g.seconds.quantile(.25); m["q3"] = g.seconds.quantile(.75)
m = m.reset_index(); m.to_csv("summary.csv", index=False)
P = m[m.kind != "stream"].threads.max()

def tex(df, name, fmt="%.4g"):
    Path(name).write_text(df.to_latex(float_format=lambda x: fmt % x, escape=True))

for kind in ("bfs", "sort"):
    d = m[(m.kind == kind) & ((m.threads == P) | m.algo.isin(["seq", "std"]))]
    wide = d.pivot_table(index="instance", columns="algo", values="seconds")
    cells = d.assign(c=[f"{r.seconds:.4g} [{r.q1:.4g}, {r.q3:.4g}]" for r in d.itertuples()])
    cells = cells.pivot(index="instance", columns="algo", values="c")
    for i in wide.index:                       # bold the fastest per instance
        b = wide.loc[i].idxmin(); cells.loc[i, b] = r"\textbf{" + cells.loc[i, b] + "}"
    cells = cells.fillna("--")
    cells.columns = [str(c).replace("_", r"\_") for c in cells.columns]
    cells.index = [str(i).replace("_", r"\_") for i in cells.index]
    Path(f"table_{kind}.tex").write_text(cells.to_latex())
    # compact table: median only, in milliseconds, best per instance in bold
    ms = wide * 1000
    cm = ms.apply(lambda col: col.map(lambda v: "--" if pd.isna(v) else (f"{v:.0f}" if v >= 100 else f"{v:.3g}")))
    for i in ms.index:
        cm.loc[i, ms.loc[i].idxmin()] = r"\textbf{" + cm.loc[i, ms.loc[i].idxmin()] + "}"
    cm.columns = [str(c).replace("_", r"\_") for c in cm.columns]
    cm.index = [str(i).replace("_", r"\_").replace("file:data/", "").replace(".txt", "") for i in cm.index]
    Path(f"table_{kind}_med.tex").write_text(cm.to_latex())
    for col in ("imbalance", "rss_kb", "work"):
        tex(d.pivot_table(index="instance", columns="algo", values=col), f"table_{kind}_{col}.tex")

    # speedup relative to the sequential baseline, geometric mean over instances
    base = m[(m.kind == kind) & (m.algo == ("seq" if kind == "bfs" else "std"))].set_index("instance").seconds
    par = m[(m.kind == kind) & ~m.algo.isin(["seq", "std"])].copy()
    par["speedup"] = base.reindex(par.instance).values / par.seconds
    s = par.groupby(["algo", "threads"]).speedup.apply(lambda x: np.exp(np.log(x).mean())).unstack(0)
    ax = s.plot(marker="o"); ax.plot(s.index, s.index, "k--", label="linear"); ax.legend()
    ax.set_xlabel("threads"); ax.set_ylabel("speedup over sequential baseline")
    plt.tight_layout(); plt.savefig(f"speedup_{kind}.pdf"); plt.close()

    # self-relative speedup and Karp-Flatt serial fraction
    one = par[par.threads == 1].set_index(["instance", "algo"]).seconds
    par["self"] = one.reindex(pd.MultiIndex.from_frame(par[["instance", "algo"]])).values / par.seconds
    kf = par[par.threads > 1].copy()
    kf["serial_fraction"] = (1 / kf["self"] - 1 / kf.threads) / (1 - 1 / kf.threads)
    if len(kf):
        tex(kf.pivot_table(index="threads", columns="algo", values="serial_fraction"), f"karp_flatt_{kind}.tex")

    # log-log scaling on synthetic/sorting instances
    d = m[(m.kind == kind) & ((m.threads == P) | m.algo.isin(["seq", "std"]))].copy()
    if kind == "bfs":
        d = d[d.instance.str.startswith("kron")].copy(); d["size"] = 2 ** d.instance.str.split(":").str[1].astype(int)
    else:
        d = d[d.instance.str.startswith("uniform")].copy(); d["size"] = d.instance.str.split(":").str[1].astype(int)
    s = d.groupby(["size", "algo"]).seconds.median().unstack()
    ax = s.plot(marker="o", loglog=True)
    ax.set_xlabel("vertices" if kind == "bfs" else "keys"); ax.set_ylabel("median time (s)")
    plt.tight_layout(); plt.savefig(f"scaling_{kind}.pdf"); plt.close()
    if len(s) > 1:
        slopes = {c: np.polyfit(np.log(s.index), np.log(s[c]), 1)[0] for c in s}
        tex(pd.DataFrame({"log-log slope": slopes}), f"slopes_{kind}.tex")

# Wilcoxon signed-rank over instances, Holm-corrected
rows = []
for kind, x, y in [("bfs", "do", "td"), ("bfs", "do", "gap"), ("bfs", "do", "do_static"), ("bfs", "td", "td_static"),
                   ("sort", "sample", "gnu"), ("sort", "merge", "gnu"), ("sort", "sample", "ips4o"),
                   ("sort", "merge", "merge_serialmerge")]:
    w = m[(m.kind == kind) & (m.threads == P)].pivot(index="instance", columns="algo", values="seconds")
    pair = w[[x, y]].dropna()
    pv = wilcoxon(pair[x], pair[y]).pvalue if len(pair) > 1 and (pair[x] != pair[y]).any() else 1.0
    rows.append([kind, x, y, len(pair), np.exp(np.log(pair[y] / pair[x]).mean()), pv])
r = pd.DataFrame(rows, columns=["kind", "A", "B", "instances", "B/A time (geomean)", "p"])
order = r.p.sort_values().index
adj = np.maximum.accumulate([min(1, r.p[i] * (len(r) - k)) for k, i in enumerate(order)])
r.loc[order, "p (Holm)"] = adj
tex(r, "wilcoxon.tex", "%.3g"); print(r.to_string(index=False))

s = m[m.kind == "stream"].set_index("threads")
ax = (s.work / s.seconds / 1e9).plot(marker="o"); ax.set_xlabel("threads"); ax.set_ylabel("triad bandwidth (GB/s)")
plt.tight_layout(); plt.savefig("bandwidth.pdf")
