#!/usr/bin/env python3
"""Draws the charts of experiments E2 and E3 from the CSV files in this folder.

Usage: python3 doc/results/plot_s2.py   (needs matplotlib; not needed to build the project)
"""
import csv
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

HERE = Path(__file__).resolve().parent
ON, OFF, INK, GREY = "#257de0", "#f47230", "#191919", "#666666"

plt.rcParams.update({"font.size": 9, "axes.edgecolor": "#bbbbbb", "axes.labelcolor": INK,
                     "xtick.color": GREY, "ytick.color": GREY, "text.color": INK,
                     "axes.spines.top": False, "axes.spines.right": False,
                     "axes.grid": True, "axes.grid.axis": "y", "grid.color": "#e6e6e6",
                     "axes.axisbelow": True})


def rows(name):
    with open(HERE / name, encoding="utf-8") as f:
        return list(csv.DictReader(f))


def plot_e2():
    data = rows("E2.csv")
    fig, axes = plt.subplots(1, 2, figsize=(8, 3.3))
    panels = (("A", "Number of files (101 directories)", "(a) More files"),
              ("B", "Depth of the tree (1000 files, 1001 directories)", "(b) Deeper tree"))
    for ax, (part, label, title) in zip(axes, panels):
        for mode, colour, marker, name in (("on", ON, "o", "inode tracking on (mydu)"),
                                           ("off", OFF, "s", "inode tracking off (mydu -n)")):
            r = [x for x in data if x["part"] == part and x["mode"] == mode]
            mean = [float(x["mean_ms"]) for x in r]
            spread = [[m - float(x["min_ms"]) for m, x in zip(mean, r)],
                      [float(x["max_ms"]) - m for m, x in zip(mean, r)]]
            ax.errorbar([int(x["value"]) for x in r], mean, yerr=spread, color=colour, marker=marker,
                        markersize=5, linewidth=2, elinewidth=1, capsize=2, label=name)
            if mode == "on":
                ax.annotate(f"{mean[-1]:.0f} ms", (int(r[-1]["value"]), mean[-1]),
                            xytext=(-8, 4), textcoords="offset points", ha="right")
        ax.set(xlabel=label, ylabel="Real time of one traversal (ms)", ylim=(0, None))
        ax.set_title(title, loc="left", fontsize=10)
    axes[0].set_xticks([0, 10000, 20000, 30000, 40000, 50000], ["0", "10k", "20k", "30k", "40k", "50k"])
    axes[1].set_xscale("log")
    axes[1].set_xticks([1, 10, 100, 1000], ["1", "10", "100", "1000"])
    axes[0].legend(frameon=False, loc="upper left")
    fig.tight_layout()
    fig.savefig(HERE / "E2.png", dpi=200)


def plot_e3():
    data = [r for r in rows("E3.csv") if r["tree"].endswith("each")]
    fig, ax = plt.subplots(figsize=(6, 3.1))
    width = 0.36
    for shift, key, colour, name in ((-0.19, "tracking_on", ON, "inode tracking on (mydu)"),
                                     (0.19, "tracking_off", OFF, "inode tracking off (mydu -n)")):
        value = [int(r[key]) / 2 ** 20 for r in data]
        bars = ax.bar([i + shift for i in range(len(data))], value, width, color=colour, label=name)
        ax.bar_label(bars, fmt="%.2f", padding=2, fontsize=8)
    expected = int(data[0]["expected_bytes"]) / 2 ** 20
    ax.axhline(expected, color=INK, linewidth=1, linestyle="--", label=f"expected value ({expected:.2f} MiB)")
    ax.set_xticks(range(len(data)), [r["names_per_file"] for r in data])
    ax.set(xlabel="Names (hard links) per file, 10 files of 100 KiB", ylabel="Computed total (MiB)")
    ax.legend(frameon=False, loc="upper left")
    fig.tight_layout()
    fig.savefig(HERE / "E3.png", dpi=200)


plot_e2()
plot_e3()
