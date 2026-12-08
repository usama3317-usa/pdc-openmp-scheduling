// workload.h
// Shared code: irregular workload generator + the CPU work for one task.
// Used by scheduler.cpp (OpenMP) and mpi_hybrid.cpp (MPI + OpenMP).
#ifndef WORKLOAD_H
#define WORKLOAD_H

#include <cmath>
#include <random>
#include <string>
#include <vector>

// How much CPU work is one "load unit". Bigger value = slower tasks.
const long WORK_PER_UNIT = 2000;

struct Task {
    int id;
    int load;   // cost of the task in load units (irregular!)
};

// Make N tasks with an irregular load pattern.
//   random     : every task gets a random load 1..100
//   increasing : task i is heavier than task i-1 (load grows 1..200)
//   skewed     : first 5% tasks are very heavy (500), the rest are light (1..10)
// A fixed seed (42) is used so every policy gets EXACTLY the same workload.
inline std::vector<Task> makeWorkload(const std::string& pattern, int n) {
    std::vector<Task> tasks(n);
    std::mt19937 rng(42);
    std::uniform_int_distribution<int> randomLoad(1, 100);
    std::uniform_int_distribution<int> lightLoad(1, 10);
    int heavyCount = n / 20;              // 5% heavy tasks
    if (heavyCount < 1) heavyCount = 1;

    for (int i = 0; i < n; i++) {
        tasks[i].id = i;
        if (pattern == "increasing")
            tasks[i].load = 1 + (int)((long)i * 200 / n);
        else if (pattern == "skewed")
            tasks[i].load = (i < heavyCount) ? 500 : lightLoad(rng);
        else // "random"
            tasks[i].load = randomLoad(rng);
    }
    return tasks;
}

// Real CPU work proportional to the load (replaces sleep() of old project).
// Returns a value so the compiler cannot remove the loop.
inline double doWork(int load) {
    double x = 0.0;
    long iterations = (long)load * WORK_PER_UNIT;
    for (long k = 0; k < iterations; k++)
        x += std::sqrt((double)(k % 1000) + 1.0);
    return x;
}

#endif
