// scheduler.cpp
// Effect of OpenMP Scheduling Policies (static, dynamic, guided) on Irregular Workloads
// Muhammad Subhan (B-28668), Usama Rasheed (B-28739)
//
// This is our old menu-based Load Balancer, but fork()/pthreads are replaced
// with an OpenMP parallel loop:  #pragma omp for schedule(runtime)
// The policy and chunk size are set at run time with omp_set_schedule().
//
// Two ways to use it:
//   1) Menu mode (interactive):   ./scheduler
//   2) Command mode (used by the GUI and run_all.sh):
//        ./scheduler experiment <pattern> <tasks> <repeats> <out.csv>
//        ./scheduler run <pattern> <tasks> <static|dynamic|guided> <chunk> <threads> <out.csv>
//      pattern = random | increasing | skewed      chunk 0 = default

#include <omp.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include "workload.h"

using namespace std;

// ---------------- Global state for the menu ----------------
vector<Task> tasks;
string currentPattern = "none";

// Result of ONE parallel execution
struct RunResult {
    double time = 0;              // total wall time (seconds)
    vector<double> threadBusy;    // how long each thread was working
    vector<int> threadTasks;      // how many tasks each thread did
    vector<long> threadLoad;      // total load units each thread did
    double imbalance = 1;         // max busy / average busy (1.0 = perfect)
};
RunResult lastRun;
bool haveLastRun = false;

// ---------------- Helpers ----------------
omp_sched_t toKind(const string& name) {
    if (name == "dynamic") return omp_sched_dynamic;
    if (name == "guided")  return omp_sched_guided;
    return omp_sched_static;
}

// Sequential version (no OpenMP) -> T1 used for speedup
double runSerial(const vector<Task>& t) {
    double sum = 0;
    double start = omp_get_wtime();
    for (size_t i = 0; i < t.size(); i++) sum += doWork(t[i].load);
    double time = omp_get_wtime() - start;
    if (sum < 0) cout << sum;     // never true, keeps 'sum' alive
    return time;
}

// Parallel version: the SAME loop, shared between threads by OpenMP
RunResult runParallel(const vector<Task>& t, const string& policy, int chunk, int threads) {
    omp_set_num_threads(threads);
    omp_set_schedule(toKind(policy), chunk);   // chunk 0 => OpenMP default

    RunResult r;
    r.threadBusy.assign(threads, 0.0);
    r.threadTasks.assign(threads, 0);
    r.threadLoad.assign(threads, 0);
    int n = (int)t.size();
    double sum = 0;

    double start = omp_get_wtime();
    #pragma omp parallel reduction(+:sum)
    {
        int tid = omp_get_thread_num();
        double myBusy = 0; int myTasks = 0; long myLoad = 0;

        #pragma omp for schedule(runtime) nowait
        for (int i = 0; i < n; i++) {
            double t0 = omp_get_wtime();
            sum += doWork(t[i].load);
            myBusy += omp_get_wtime() - t0;
            myTasks++;
            myLoad += t[i].load;
        }
        // each thread writes only its own slot -> no race
        r.threadBusy[tid] = myBusy;
        r.threadTasks[tid] = myTasks;
        r.threadLoad[tid] = myLoad;
    }
    r.time = omp_get_wtime() - start;
    if (sum < 0) cout << sum;

    double maxBusy = 0, total = 0;
    for (double b : r.threadBusy) { maxBusy = max(maxBusy, b); total += b; }
    double avg = total / threads;
    r.imbalance = (avg > 0) ? maxBusy / avg : 1.0;
    return r;
}

void printRun(const RunResult& r) {
    printf("\n%-8s %-8s %-12s %-10s\n", "Thread", "Tasks", "Load units", "Busy (s)");
    for (size_t i = 0; i < r.threadBusy.size(); i++)
        printf("%-8zu %-8d %-12ld %-10.4f\n", i, r.threadTasks[i], r.threadLoad[i], r.threadBusy[i]);
    printf("Total time = %.4f s   Load imbalance = %.2f (1.00 is perfect)\n", r.time, r.imbalance);
}

// Save per-thread loads of one run (GUI draws a bar chart from it)
// Make the folder of a file (e.g. "results/") if it does not exist
void makeFolderFor(const string& file) {
    filesystem::path folder = filesystem::path(file).parent_path();
    if (!folder.empty()) filesystem::create_directories(folder);
}

void saveRunCsv(const RunResult& r, const string& file) {
    makeFolderFor(file);
    ofstream f(file);
    f << "thread,tasks,load_units,busy_time\n";
    for (size_t i = 0; i < r.threadBusy.size(); i++)
        f << i << "," << r.threadTasks[i] << "," << r.threadLoad[i] << "," << r.threadBusy[i] << "\n";
}

// ---------------- The scheduling experiment ----------------
// static/dynamic/guided  x  chunk {default,1,4,16,64}  x  threads {1,2,4,8}
// each configuration repeated 'repeats' times, average time is used.
void runExperiment(const vector<Task>& t, const string& pattern, int repeats, const string& outFile) {
    const string policies[] = {"static", "dynamic", "guided"};
    const int chunks[] = {0, 1, 4, 16, 64};
    const int threadList[] = {1, 2, 4, 8};

    // T1 = average sequential time
    runSerial(t);                 // warm-up run (not counted)
    double t1 = 0;
    for (int k = 0; k < repeats; k++) t1 += runSerial(t);
    t1 /= repeats;
    printf("Serial time T1 = %.4f s  (pattern=%s, tasks=%zu, CPU cores=%d)\n",
           t1, pattern.c_str(), t.size(), omp_get_num_procs());
    fflush(stdout);

    makeFolderFor(outFile);
    ofstream f(outFile);
    f << "pattern,schedule,chunk,threads,time,speedup,efficiency,imbalance,serial_time\n";
    printf("%-8s %-6s %-7s %-9s %-8s %-10s %-9s\n",
           "Policy", "Chunk", "Threads", "Time(s)", "Speedup", "Efficiency", "Imbalance");

    for (const string& p : policies)
        for (int c : chunks)
            for (int th : threadList) {
                double timeSum = 0, imbSum = 0;
                for (int k = 0; k < repeats; k++) {
                    RunResult r = runParallel(t, p, c, th);
                    timeSum += r.time;
                    imbSum += r.imbalance;
                }
                double tp = timeSum / repeats;
                double speedup = t1 / tp;              // S = T1 / Tp
                double efficiency = speedup / th;      // E = S / p
                double imb = imbSum / repeats;
                string chunkName = (c == 0) ? "default" : to_string(c);

                f << pattern << "," << p << "," << chunkName << "," << th << ","
                  << tp << "," << speedup << "," << efficiency << "," << imb << "," << t1 << "\n";
                printf("%-8s %-6s %-7d %-9.4f %-8.2f %-10.2f %-9.2f\n",
                       p.c_str(), chunkName.c_str(), th, tp, speedup, efficiency, imb);
                fflush(stdout);   // so the GUI sees each line immediately
            }
    printf("Results saved to %s\n", outFile.c_str());
}

// ---------------- Menu functions ----------------
void addTasks() {
    int choice, n;
    cout << "Workload pattern: 1) random  2) increasing  3) skewed : ";
    cin >> choice;
    cout << "Number of tasks: ";
    cin >> n;
    if (n <= 0) { cout << "Invalid number.\n"; return; }
    currentPattern = (choice == 2) ? "increasing" : (choice == 3) ? "skewed" : "random";
    tasks = makeWorkload(currentPattern, n);
    cout << n << " tasks created with '" << currentPattern << "' pattern.\n";
}

void assignAndExecute() {
    if (tasks.empty()) { cout << "No tasks. Add tasks first.\n"; return; }
    int choice, chunk, threads;
    cout << "Policy: 1) static  2) dynamic  3) guided : ";
    cin >> choice;
    cout << "Chunk size (0 = default): ";
    cin >> chunk;
    cout << "Number of threads: ";
    cin >> threads;
    if (threads <= 0) { cout << "Invalid threads.\n"; return; }
    string policy = (choice == 2) ? "dynamic" : (choice == 3) ? "guided" : "static";
    lastRun = runParallel(tasks, policy, chunk, threads);
    haveLastRun = true;
    cout << "Executed with schedule(" << policy << ", " << chunk << ") on " << threads << " threads";
    printRun(lastRun);
}

void showStatus() {
    long total = 0; int large = 0;
    for (const Task& t : tasks) { total += t.load; if (t.load > 50) large++; }
    cout << "\nPattern: " << currentPattern << "   Tasks: " << tasks.size()
         << "   Large(>50): " << large << "   Small: " << tasks.size() - large
         << "   Total load: " << total << " units\n";
    cout << "First tasks (id:load): ";
    for (size_t i = 0; i < tasks.size() && i < 15; i++) cout << tasks[i].id << ":" << tasks[i].load << " ";
    cout << "\n";
    if (haveLastRun) { cout << "Last execution:"; printRun(lastRun); }
}

void experimentMenu() {
    if (tasks.empty()) { cout << "No tasks. Add tasks first.\n"; return; }
    int repeats;
    cout << "Repeats per configuration (e.g. 5): ";
    cin >> repeats;
    if (repeats <= 0) repeats = 1;
    string file = "results/results_" + currentPattern + ".csv";
    runExperiment(tasks, currentPattern, repeats, file);
}

void menu() {
    int choice = -1;
    while (choice != 0) {
        cout << "\n===== OpenMP Load Balancer =====\n"
             << "1. Add Tasks\n"
             << "2. Assign & Execute\n"
             << "3. Show Status\n"
             << "4. Run Scheduling Experiment\n"
             << "5. Reset\n"
             << "0. Exit\n"
             << "Choice: ";
        if (!(cin >> choice)) break;
        switch (choice) {
            case 1: addTasks(); break;
            case 2: assignAndExecute(); break;
            case 3: showStatus(); break;
            case 4: experimentMenu(); break;
            case 5: tasks.clear(); currentPattern = "none"; haveLastRun = false;
                    cout << "All tasks removed.\n"; break;
            case 0: cout << "Bye!\n"; break;
            default: cout << "Wrong choice.\n";
        }
    }
}

// ---------------- main ----------------
int main(int argc, char* argv[]) {
    if (argc == 1) { menu(); return 0; }

    string mode = argv[1];
    if (mode == "experiment" && argc == 6) {
        string pattern = argv[2];
        vector<Task> t = makeWorkload(pattern, atoi(argv[3]));
        runExperiment(t, pattern, atoi(argv[4]), argv[5]);
        return 0;
    }
    if (mode == "run" && argc == 8) {
        string pattern = argv[2];
        vector<Task> t = makeWorkload(pattern, atoi(argv[3]));
        string policy = argv[4];
        int chunk = atoi(argv[5]), threads = atoi(argv[6]);
        RunResult r = runParallel(t, policy, chunk, threads);
        printf("Pattern=%s tasks=%zu schedule(%s,%d) threads=%d",
               pattern.c_str(), t.size(), policy.c_str(), chunk, threads);
        printRun(r);
        saveRunCsv(r, argv[7]);
        return 0;
    }
    cout << "Usage:\n"
         << "  ./scheduler                      (menu mode)\n"
         << "  ./scheduler experiment <pattern> <tasks> <repeats> <out.csv>\n"
         << "  ./scheduler run <pattern> <tasks> <policy> <chunk> <threads> <out.csv>\n";
    return 1;
}
