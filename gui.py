#!/usr/bin/env python3
"""
gui.py - simple Tkinter front end for the OpenMP scheduling project.

The GUI does NOT do the parallel work itself. It only:
  1) runs the compiled C++ program  ./scheduler  with the chosen settings,
  2) shows its output live,
  3) reads the CSV file it writes and shows a table + graphs (matplotlib).

Run (inside WSL, from the project folder):   python3 gui.py
"""
import os
import queue
import subprocess
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg
from matplotlib.figure import Figure

import plot_results as pr

HERE = os.path.dirname(os.path.abspath(__file__))
PROGRAM = os.path.join(HERE, "scheduler")
RESULTS = os.path.join(HERE, "results")
GRAPHS = ["Execution time", "Speedup", "Efficiency", "Load imbalance",
          "Chunk size effect", "Thread load (single run)"]


class App:
    def __init__(self, root):
        self.root = root
        root.title("OpenMP Scheduling on Irregular Workloads")
        root.geometry("1050x720")
        self.rows = []               # experiment results (from CSV)
        self.single_run_csv = None   # per-thread file of the last single run
        self.lines = queue.Queue()   # output lines coming from the C++ program
        os.makedirs(RESULTS, exist_ok=True)

        # ---------- Row 1: experiment settings ----------
        top = ttk.LabelFrame(root, text="Experiment (static vs dynamic vs guided)")
        top.pack(fill="x", padx=8, pady=4)
        self.pattern = self._combo(top, "Workload:", ["random", "increasing", "skewed"], "skewed")
        self.tasks = self._entry(top, "Tasks:", "1000")
        self.repeats = self._entry(top, "Repeats:", "5")
        ttk.Button(top, text="1. Build (make)", command=self.build).pack(side="left", padx=4)
        ttk.Button(top, text="2. Run Experiment", command=self.run_experiment).pack(side="left", padx=4)
        ttk.Button(top, text="Load CSV...", command=self.load_csv_dialog).pack(side="left", padx=4)

        # ---------- Row 2: single run ----------
        one = ttk.LabelFrame(root, text="Single run (see how work is divided between threads)")
        one.pack(fill="x", padx=8, pady=4)
        self.policy = self._combo(one, "Policy:", ["static", "dynamic", "guided"], "static")
        self.chunk = self._combo(one, "Chunk:", ["0", "1", "4", "16", "64"], "0")
        self.threads = self._combo(one, "Threads:", ["1", "2", "4", "8"], "4")
        ttk.Button(one, text="Run Once", command=self.run_single).pack(side="left", padx=4)
        ttk.Label(one, text="(chunk 0 = default)").pack(side="left", padx=4)

        # ---------- Tabs: Graphs / Table / Output ----------
        tabs = ttk.Notebook(root)
        tabs.pack(fill="both", expand=True, padx=8, pady=4)
        self.tabs = tabs

        g = ttk.Frame(tabs)
        tabs.add(g, text="Graphs")
        bar = ttk.Frame(g)
        bar.pack(fill="x")
        self.graph = self._combo(bar, "Graph:", GRAPHS, GRAPHS[1], width=22)
        self.graph_chunk = self._combo(bar, "Chunk:", pr.CHUNKS, "default")
        self.graph_threads = self._combo(bar, "Threads (chunk graph):", ["1", "2", "4", "8"], "4")
        for c in (self.graph, self.graph_chunk, self.graph_threads):
            c.bind("<<ComboboxSelected>>", lambda e: self.draw())
        ttk.Button(bar, text="Save PNG", command=self.save_png).pack(side="left", padx=4)
        self.fig = Figure(figsize=(8, 4.5), dpi=100)
        self.canvas = FigureCanvasTkAgg(self.fig, master=g)
        self.canvas.get_tk_widget().pack(fill="both", expand=True)

        t = ttk.Frame(tabs)
        tabs.add(t, text="Table")
        cols = ("schedule", "chunk", "threads", "time", "speedup", "efficiency", "imbalance")
        self.table = ttk.Treeview(t, columns=cols, show="headings")
        for c in cols:
            self.table.heading(c, text=c.capitalize())
            self.table.column(c, width=110, anchor="center")
        scroll = ttk.Scrollbar(t, command=self.table.yview)
        self.table.configure(yscrollcommand=scroll.set)
        self.table.pack(side="left", fill="both", expand=True)
        scroll.pack(side="right", fill="y")

        o = ttk.Frame(tabs)
        tabs.add(o, text="Program output")
        self.output = tk.Text(o, font=("Courier", 10))
        self.output.pack(fill="both", expand=True)

        # ---------- Status line ----------
        self.status = tk.StringVar(value="Step 1: Build.  Step 2: Run Experiment.")
        ttk.Label(root, textvariable=self.status, font=("Arial", 11, "bold")).pack(
            fill="x", padx=8, pady=4)
        self.root.after(100, self.read_output)

    # ---- small widget helpers ----
    def _combo(self, parent, label, values, default, width=10):
        ttk.Label(parent, text=label).pack(side="left", padx=(8, 2))
        c = ttk.Combobox(parent, values=values, width=width, state="readonly")
        c.set(default)
        c.pack(side="left")
        return c

    def _entry(self, parent, label, default):
        ttk.Label(parent, text=label).pack(side="left", padx=(8, 2))
        e = ttk.Entry(parent, width=7)
        e.insert(0, default)
        e.pack(side="left")
        return e

    # ---- running the C++ program in the background ----
    def run_command(self, cmd, when_done):
        """Run a command in a background thread so the window does not freeze."""
        self.output.delete("1.0", "end")
        self.tabs.select(2)  # show the output tab while it runs
        self.lines.put("$ " + " ".join(cmd) + "\n")

        def worker():
            try:
                p = subprocess.Popen(cmd, cwd=HERE, stdout=subprocess.PIPE,
                                     stderr=subprocess.STDOUT, text=True)
                for line in p.stdout:
                    self.lines.put(line)
                p.wait()
                self.lines.put(("DONE", p.returncode, when_done))
            except FileNotFoundError as err:
                self.lines.put(f"ERROR: {err}\n")
                self.lines.put(("DONE", -1, None))

        threading.Thread(target=worker, daemon=True).start()

    def read_output(self):
        """Every 100 ms move new output lines into the text box."""
        while not self.lines.empty():
            item = self.lines.get()
            if isinstance(item, tuple):
                _, code, when_done = item
                if code == 0 and when_done:
                    when_done()
                elif code != 0:
                    self.status.set("Program failed - see the Program output tab.")
            else:
                self.output.insert("end", item)
                self.output.see("end")
        self.root.after(100, self.read_output)

    def check_program(self):
        if not os.path.exists(PROGRAM):
            messagebox.showwarning("Not built", "Click '1. Build (make)' first.")
            return False
        return True

    # ---- button actions ----
    def build(self):
        self.status.set("Building with make ...")
        self.run_command(["make"], lambda: self.status.set("Build OK. Now click Run Experiment."))

    def run_experiment(self):
        if not self.check_program():
            return
        pattern = self.pattern.get()
        out = os.path.join(RESULTS, f"results_{pattern}.csv")
        self.status.set(f"Running experiment on '{pattern}' workload ... please wait")
        self.run_command([PROGRAM, "experiment", pattern, self.tasks.get(),
                          self.repeats.get(), out], lambda: self.load_csv(out))

    def run_single(self):
        if not self.check_program():
            return
        out = os.path.join(RESULTS, "thread_loads.csv")
        title = (f"{self.pattern.get()} workload, schedule({self.policy.get()}, "
                 f"{self.chunk.get()}), {self.threads.get()} threads")

        def done():
            self.single_run_csv = (out, title)
            self.graph.set(GRAPHS[-1])
            self.status.set("Single run done: " + title)
            self.draw()
            self.tabs.select(0)

        self.run_command([PROGRAM, "run", self.pattern.get(), self.tasks.get(),
                          self.policy.get(), self.chunk.get(), self.threads.get(), out], done)

    def load_csv_dialog(self):
        path = filedialog.askopenfilename(initialdir=RESULTS, filetypes=[("CSV", "*.csv")])
        if path:
            self.load_csv(path)

    def load_csv(self, path):
        try:
            self.rows = pr.load_csv(path)
        except Exception as err:
            messagebox.showerror("Cannot read CSV", str(err))
            return
        self.table.delete(*self.table.get_children())
        for r in self.rows:
            self.table.insert("", "end", values=(
                r["schedule"], r["chunk"], r["threads"], f"{r['time']:.4f}",
                f"{r['speedup']:.2f}", f"{r['efficiency']:.2f}", f"{r['imbalance']:.2f}"))
        b = pr.best_config(self.rows)
        self.status.set(
            f"[{b['pattern']}]  Serial T1 = {b['serial_time']:.3f}s   BEST: schedule({b['schedule']}, "
            f"chunk {b['chunk']}) with {b['threads']} threads -> {b['time']:.4f}s, "
            f"speedup {b['speedup']:.2f}")
        if self.graph.get() == GRAPHS[-1]:
            self.graph.set(GRAPHS[1])
        self.draw()
        self.tabs.select(0)

    def draw(self):
        self.fig.clear()
        ax = self.fig.add_subplot(111)
        kind, chunk = self.graph.get(), self.graph_chunk.get()
        if kind == GRAPHS[-1]:
            if self.single_run_csv:
                pr.plot_thread_load(ax, *self.single_run_csv)
            else:
                ax.text(0.5, 0.5, "Click 'Run Once' first", ha="center", transform=ax.transAxes)
        elif not self.rows:
            ax.text(0.5, 0.5, "Run an experiment or load a CSV first", ha="center",
                    transform=ax.transAxes)
        elif kind == "Execution time":
            pr.plot_time(ax, self.rows, chunk)
        elif kind == "Speedup":
            pr.plot_speedup(ax, self.rows, chunk)
        elif kind == "Efficiency":
            pr.plot_efficiency(ax, self.rows, chunk)
        elif kind == "Load imbalance":
            pr.plot_imbalance(ax, self.rows, chunk)
        elif kind == "Chunk size effect":
            pr.plot_chunk_effect(ax, self.rows, int(self.graph_threads.get()))
        self.fig.tight_layout()
        self.canvas.draw()

    def save_png(self):
        path = filedialog.asksaveasfilename(initialdir=RESULTS, defaultextension=".png")
        if path:
            self.fig.savefig(path, dpi=120)
            self.status.set("Saved " + path)


if __name__ == "__main__":
    root = tk.Tk()
    App(root)
    root.mainloop()
