// mpi_hybrid.cpp   (OPTIONAL part)
// Hybrid MPI + OpenMP version of the same irregular workload.
//   1) Rank 0 creates the tasks and sends a part to every process (MPI_Scatterv)
//   2) Every process runs its part with OpenMP: schedule(runtime)
//   3) Results are collected on rank 0 (MPI_Reduce + MPI_Gather)
//
// Compile: mpic++ -O2 -fopenmp -o mpi_hybrid mpi_hybrid.cpp
// Run:     mpirun -np 2 ./mpi_hybrid <pattern> <tasks> <policy> <chunk> <threads>
// Example: mpirun -np 2 ./mpi_hybrid skewed 1000 dynamic 4 2

#include <mpi.h>
#include <omp.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "workload.h"

using namespace std;

int main(int argc, char* argv[]) {
    int provided;
    MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);
    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    // default settings, can be changed from command line
    string pattern = (argc > 1) ? argv[1] : "random";
    int n          = (argc > 2) ? atoi(argv[2]) : 1000;
    string policy  = (argc > 3) ? argv[3] : "dynamic";
    int chunk      = (argc > 4) ? atoi(argv[4]) : 4;
    int threads    = (argc > 5) ? atoi(argv[5]) : 2;

    // ---- Step 1: rank 0 makes the loads, then divides them ----
    vector<int> allLoads;
    if (rank == 0) {
        vector<Task> tasks = makeWorkload(pattern, n);
        for (const Task& t : tasks) allLoads.push_back(t.load);
    }
    // how many tasks each rank gets (contiguous blocks)
    vector<int> counts(size), displs(size);
    for (int r = 0, offset = 0; r < size; r++) {
        counts[r] = n / size + (r < n % size ? 1 : 0);
        displs[r] = offset;
        offset += counts[r];
    }
    vector<int> myLoads(counts[rank]);
    MPI_Scatterv(allLoads.data(), counts.data(), displs.data(), MPI_INT,
                 myLoads.data(), counts[rank], MPI_INT, 0, MPI_COMM_WORLD);

    // ---- Step 2: each rank runs its tasks with OpenMP ----
    omp_sched_t kind = (policy == "dynamic") ? omp_sched_dynamic
                     : (policy == "guided")  ? omp_sched_guided : omp_sched_static;
    omp_set_schedule(kind, chunk);
    omp_set_num_threads(threads);

    MPI_Barrier(MPI_COMM_WORLD);          // start everyone together
    double start = MPI_Wtime();
    double sum = 0;
    int m = (int)myLoads.size();
    #pragma omp parallel for schedule(runtime) reduction(+:sum)
    for (int i = 0; i < m; i++)
        sum += doWork(myLoads[i]);
    double myTime = MPI_Wtime() - start;

    long myLoadTotal = 0;
    for (int l : myLoads) myLoadTotal += l;

    // ---- Step 3: collect results on rank 0 ----
    double maxTime, totalSum;
    MPI_Reduce(&myTime, &maxTime, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(&sum, &totalSum, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    vector<double> allTimes(size);
    vector<long> allLoadTotals(size);
    MPI_Gather(&myTime, 1, MPI_DOUBLE, allTimes.data(), 1, MPI_DOUBLE, 0, MPI_COMM_WORLD);
    MPI_Gather(&myLoadTotal, 1, MPI_LONG, allLoadTotals.data(), 1, MPI_LONG, 0, MPI_COMM_WORLD);

    if (rank == 0) {
        printf("Hybrid MPI+OpenMP: %d processes x %d threads, pattern=%s, tasks=%d, schedule(%s,%d)\n",
               size, threads, pattern.c_str(), n, policy.c_str(), chunk);
        for (int r = 0; r < size; r++)
            printf("  Rank %d: %d tasks, %ld load units, time %.4f s\n",
                   r, counts[r], allLoadTotals[r], allTimes[r]);
        printf("Total time (slowest rank) = %.4f s   checksum = %.0f\n", maxTime, totalSum);
    }

    MPI_Finalize();
    return 0;
}
