#!/bin/bash
# run_all.sh - builds everything, runs the experiment on all 3 workloads,
# and saves graphs (PNG) for the report.   Usage:  ./run_all.sh
set -e
cd "$(dirname "$0")"
TASKS=1000
REPEATS=5

echo "=== 1) Building ==="
make
mkdir -p results

echo "=== 2) Running experiments (takes a few minutes) ==="
for pattern in random increasing skewed; do
    echo "--- workload: $pattern ---"
    ./scheduler experiment $pattern $TASKS $REPEATS results/results_$pattern.csv
done

echo "=== 3) Making graphs ==="
python3 plot_results.py results/results_random.csv results/results_increasing.csv results/results_skewed.csv

echo "=== 4) Optional MPI + OpenMP hybrid ==="
if command -v mpic++ >/dev/null; then
    make mpi
    mpirun --oversubscribe -np 2 ./mpi_hybrid skewed $TASKS dynamic 4 2
else
    echo "mpic++ not found, skipping MPI part"
fi
echo "Done. CSV files and graphs are in the results/ folder."
