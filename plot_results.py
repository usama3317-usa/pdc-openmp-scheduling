#!/usr/bin/env python3
"""
plot_results.py - draws the graphs from the CSV files made by ./scheduler

Used in two ways:
  1) By gui.py (it imports the plot_* functions and shows them in the window)
  2) Alone, to save PNG graphs for the report:
         python3 plot_results.py results/results_random.csv
     -> PNG files are saved in results/graphs/
"""
import csv
import os
import sys

import matplotlib
import matplotlib.pyplot as plt

# One fixed colour per policy (same colour in every graph)
COLORS = {"static": "#257de0", "dynamic": "#f47230", "guided": "#00b894"}
MARKERS = {"static": "o", "dynamic": "s", "guided": "^"}
POLICIES = ["static", "dynamic", "guided"]
CHUNKS = ["default", "1", "4", "16", "64"]
INK, GRID = "#666666", "#e7e7e7"


def load_csv(path):
    """Read the experiment CSV into a list of dicts (numbers converted)."""
    rows = []
    with open(path) as f:
        for r in csv.DictReader(f):
            for key in ("time", "speedup", "efficiency", "imbalance", "serial_time"):
                r[key] = float(r[key])
            r["threads"] = int(r["threads"])
            rows.append(r)
    return rows


def best_config(rows):
    """The row with the smallest execution time."""
    return min(rows, key=lambda r: r["time"])


def _style(ax, title, xlabel, ylabel):
    ax.set_title(title, fontsize=11, color="#191919", loc="left")
    ax.set_xlabel(xlabel, color=INK)
    ax.set_ylabel(ylabel, color=INK)
    ax.grid(True, color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    for side in ("left", "bottom"):
        ax.spines[side].set_color("#c2c2c2")
    ax.tick_params(colors=INK)


def _line_by_threads(ax, rows, chunk, key):
    """Draw one line per policy: value of 'key' vs number of threads."""
    for p in POLICIES:
        data = sorted((r["threads"], r[key]) for r in rows
                      if r["schedule"] == p and r["chunk"] == chunk)
        if data:
            xs, ys = zip(*data)
            ax.plot(xs, ys, marker=MARKERS[p], color=COLORS[p], linewidth=2,
                    markersize=7, label=p)
    threads = sorted({r["threads"] for r in rows})
    ax.set_xticks(threads)
    return threads


def plot_time(ax, rows, chunk="default"):
    _line_by_threads(ax, rows, chunk, "time")
    _style(ax, f"Execution time (chunk = {chunk})", "Threads", "Time (seconds)")
    ax.set_ylim(bottom=0)
    ax.legend(frameon=False, loc="upper left", bbox_to_anchor=(1.0, 1.0))


def plot_speedup(ax, rows, chunk="default"):
    threads = _line_by_threads(ax, rows, chunk, "speedup")
    ax.plot(threads, threads, linestyle="--", color="#999999", linewidth=1.5,
            label="ideal (S = p)")
    _style(ax, f"Speedup = T1 / Tp (chunk = {chunk})", "Threads", "Speedup")
    ax.set_ylim(bottom=0)
    ax.legend(frameon=False, loc="upper left", bbox_to_anchor=(1.0, 1.0))


def plot_efficiency(ax, rows, chunk="default"):
    _line_by_threads(ax, rows, chunk, "efficiency")
    ax.axhline(1.0, linestyle="--", color="#999999", linewidth=1.5, label="ideal (E = 1)")
    _style(ax, f"Efficiency = Speedup / p (chunk = {chunk})", "Threads", "Efficiency")
    ax.set_ylim(0, 1.2)
    ax.legend(frameon=False, loc="upper left", bbox_to_anchor=(1.0, 1.0))


def plot_chunk_effect(ax, rows, threads=4):
    """Grouped bars: time for each chunk size, one bar per policy."""
    width = 0.26
    for i, p in enumerate(POLICIES):
        ys = []
        for c in CHUNKS:
            match = [r["time"] for r in rows
                     if r["schedule"] == p and r["chunk"] == c and r["threads"] == threads]
            ys.append(match[0] if match else 0)
        xs = [k + (i - 1) * width for k in range(len(CHUNKS))]
        ax.bar(xs, ys, width=width - 0.03, color=COLORS[p], label=p)
    ax.set_xticks(range(len(CHUNKS)))
    ax.set_xticklabels(CHUNKS)
    _style(ax, f"Effect of chunk size ({threads} threads)", "Chunk size", "Time (seconds)")
    ax.legend(frameon=False, loc="upper left", bbox_to_anchor=(1.0, 1.0))


def plot_imbalance(ax, rows, chunk="default"):
    _line_by_threads(ax, rows, chunk, "imbalance")
    ax.axhline(1.0, linestyle="--", color="#999999", linewidth=1.5, label="perfect balance")
    _style(ax, f"Load imbalance = max busy / avg busy (chunk = {chunk})",
           "Threads", "Imbalance (1 = perfect)")
    ax.legend(frameon=False, loc="upper left", bbox_to_anchor=(1.0, 1.0))


def plot_thread_load(ax, path, title=""):
    """Bar chart of busy time per thread for ONE run (file from './scheduler run')."""
    threads, busy = [], []
    with open(path) as f:
        for r in csv.DictReader(f):
            threads.append(int(r["thread"]))
            busy.append(float(r["busy_time"]))
    ax.bar(threads, busy, color=COLORS["static"], width=0.6)
    ax.set_xticks(threads)
    _style(ax, title or "Work done by each thread", "Thread id", "Busy time (seconds)")


def save_all(csv_path):
    """Save every graph as PNG for the report."""
    matplotlib.use("Agg")
    rows = load_csv(csv_path)
    pattern = rows[0]["pattern"]
    out_dir = os.path.join(os.path.dirname(csv_path) or ".", "graphs")
    os.makedirs(out_dir, exist_ok=True)
    graphs = {
        "time": lambda ax: plot_time(ax, rows),
        "speedup": lambda ax: plot_speedup(ax, rows),
        "efficiency": lambda ax: plot_efficiency(ax, rows),
        "imbalance": lambda ax: plot_imbalance(ax, rows),
        "chunk_effect": lambda ax: plot_chunk_effect(ax, rows, 4),
    }
    for name, draw in graphs.items():
        fig, ax = plt.subplots(figsize=(7, 4.5))
        draw(ax)
        fig.suptitle(f"Workload: {pattern}", x=0.01, ha="left", fontsize=9, color=INK)
        fig.tight_layout()
        file = os.path.join(out_dir, f"{pattern}_{name}.png")
        fig.savefig(file, dpi=120)
        plt.close(fig)
        print("saved", file)
    b = best_config(rows)
    print(f"Best for {pattern}: schedule({b['schedule']}, {b['chunk']}) with "
          f"{b['threads']} threads, time {b['time']:.4f}s, speedup {b['speedup']:.2f}")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("Usage: python3 plot_results.py results/results_random.csv [more.csv ...]")
        sys.exit(1)
    for path in sys.argv[1:]:
        save_all(path)
