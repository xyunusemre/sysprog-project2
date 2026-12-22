#!/usr/bin/env python3
"""Draws Figure E4.1 from E4.csv (20 MiB file) and E4_large.csv (512 MiB file).

Usage: python3 doc/results/plot_s3.py   (needs matplotlib; not needed to build the project)
"""
import csv
from collections import defaultdict
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

HERE = Path(__file__).resolve().parent
SYSCALL, STDIO, INK, GREY = "#257de0", "#f47230", "#191919", "#666666"
SIZES = {128: "128 B", 1024: "1 KiB", 8192: "8 KiB", 65536: "64 KiB"}

plt.rcParams.update({"font.size": 9, "axes.edgecolor": "#bbbbbb", "axes.labelcolor": INK,
                     "xtick.color": GREY, "ytick.color": GREY, "text.color": INK,
                     "axes.spines.top": False, "axes.spines.right": False,
                     "axes.grid": True, "axes.grid.axis": "y", "grid.color": "#e6e6e6",
                     "axes.axisbelow": True})


def real_times(name):
    """{(method, buffer): [real time of every run in s]}"""
    runs = defaultdict(list)
    with open(HERE / name, encoding="utf-8") as f:
        for row in csv.DictReader(f):
            runs[row["method"], int(row["buffer"])].append(float(row["real"]))
    return runs


def draw_methods(ax, runs):
    for method, colour, marker, label in (("B", SYSCALL, "o", "B: read/write"),
                                          ("D", STDIO, "s", "D: fread/fwrite")):
        x = sorted(b for m, b in runs if m == method)
        mean = [sum(runs[method, b]) / len(runs[method, b]) for b in x]
        spread = [[m - min(runs[method, b]) for m, b in zip(mean, x)],
                  [max(runs[method, b]) - m for m, b in zip(mean, x)]]
        ax.errorbar(x, mean, yerr=spread, color=colour, marker=marker, markersize=5,
                    linewidth=2, elinewidth=1, capsize=2, label=label)
    ax.set_xscale("log", base=2)
    ax.set_xticks(x, [SIZES[b] for b in x])
    ax.minorticks_off()
    ax.set(xlabel="Buffer size (logarithmic)")


small, large = real_times("E4.csv"), real_times("E4_large.csv")
fig, (left, right) = plt.subplots(1, 2, figsize=(8, 3.3))

draw_methods(left, small)
for method, text, style in (("A", "A: read/write, 1 byte", "--"), ("C", "C: fgetc/fputc", ":")):
    value = sum(small[method, 1]) / len(small[method, 1])
    left.axhline(value, color=GREY, linestyle=style, linewidth=1.3, label=f"{text} ({value:.2f} s)")
left.axhspan(0.004, 0.01, color="#f0f0f0", zorder=0)
left.text(128, 0.0052, "below the 0.01 s resolution of the timer", color=GREY, fontsize=7.5)
left.set_yscale("log")
left.set(ylabel="Real time of one copy (s, logarithmic)", ylim=(0.004, 100))
left.set_title("(a) 20 MiB file, all methods", loc="left", fontsize=10)
left.legend(frameon=False, fontsize=7.5, loc="upper right", bbox_to_anchor=(1.0, 0.9))

draw_methods(right, large)
right.set(ylabel="Real time of one copy (s)", ylim=(0, None))
right.set_title("(b) 512 MiB file, large buffers", loc="left", fontsize=10)
right.legend(frameon=False, loc="lower left")

fig.tight_layout()
fig.savefig(HERE / "E4_chart.png", dpi=200)
