#!/usr/bin/env python3
"""Generate Figure E4.1 from doc/results/E4.csv."""
import csv
from collections import defaultdict
from pathlib import Path
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parent
CSV_PATH = ROOT / "E4.csv"
OUT_PATH = ROOT / "E4_chart.png"

means = defaultdict(list)
with CSV_PATH.open(newline="") as f:
    for row in csv.DictReader(f):
        key = (row["method"], int(row["buffer"]))
        means[key].append(float(row["real"]))

avg = {k: sum(v) / len(v) for k, v in means.items()}

bufs = [128, 1024, 8192, 65536]
b_vals = [avg[("B", b)] for b in bufs]
d_vals = [avg[("D", b)] for b in bufs]
a_val = avg[("A", 1)]
c_val = avg[("C", 1)]

plt.figure(figsize=(8, 5))
plt.plot(bufs, b_vals, marker="o", linewidth=2, label="Method B: read/write (syscall)")
plt.plot(bufs, d_vals, marker="s", linewidth=2, label="Method D: fread/fwrite (stdio)")
plt.axhline(a_val, color="tab:red", linestyle="--", linewidth=1.5,
            label=f"Method A: 1 B read/write ({a_val:.3f} s)")
plt.axhline(c_val, color="tab:green", linestyle=":", linewidth=1.8,
            label=f"Method C: fgetc/fputc ({c_val:.3f} s)")

plt.xscale("log", base=2)
plt.yscale("log")
plt.xticks(bufs, ["128 B", "1 KiB", "8 KiB", "64 KiB"])
plt.xlabel("Buffer Size (log scale)")
plt.ylabel("Mean Real Time (s, log scale)")
plt.title("Figure E4.1: 20 MiB File Copy Real Time vs. Buffer Size")
plt.grid(True, which="both", linestyle="--", alpha=0.4)
plt.legend()
plt.tight_layout()
plt.savefig(OUT_PATH, dpi=150)
print(f"Saved chart to {OUT_PATH}")