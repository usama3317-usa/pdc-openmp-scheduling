# Viva Guide (simple explanation)

## 1. Project ek line mein
Hum ne same irregular workload ko OpenMP ki teen scheduling policies (static, dynamic, guided) se chalaya, alag alag threads (1, 2, 4, 8) aur chunk sizes (default, 1, 4, 16, 64) ke saath, aur time, speedup, efficiency aur load imbalance compare kiya.

## 2. Irregular workload kya hai?
Jab har task ka kaam (time) alag ho. Hamare 3 patterns (`workload.h`):

| Pattern | Kaise banta hai | Kyun |
|---|---|---|
| **random** | har task ka load 1 se 100 random | normal real life jaisa mix |
| **increasing** | task i ka load i ke saath barhta hai (1 se 200) | aakhri tasks sab se heavy |
| **skewed** | pehle 5% tasks bohat heavy (500), baaki light (1-10) | kuch heavy tasks ek jagah |

Seed fixed (42) hai, is liye har policy ko **bilkul same workload** milta hai, comparison fair hai.
`doWork(load)` real CPU calculation karta hai (`sqrt` loop), purane project ke `sleep()` ki jagah, kyun ke sleep CPU use nahi karta.

## 3. Teen scheduling policies (sab se important)
Loop: `for i = 0 .. N-1` tasks. OpenMP iterations threads mein kaise baantta hai:

- **static**: Loop shuru hone se **pehle** hi divide. Default mein N/p ke barabar blocks (thread 0 ko pehle 250, thread 1 ko agle 250...). `chunk = c` ho to c-c ke tukre round-robin.
  Overhead sab se kam, lekin agar heavy tasks ek block mein hon to ek thread zyada kaam karta hai, baaki wait karte hain.
- **dynamic**: Jo thread free ho, woh queue se agla chunk (default 1) uthata hai. Runtime par balance hota hai.
  Irregular kaam ke liye best, lekin har chunk lene ka thora overhead.
- **guided**: dynamic jaisa, lekin chunk **bara se chhota** hota jata hai (remaining/threads). Shuru mein bare chunks (kam overhead), aakhir mein chhote (achha balance).

Code mein sirf ek line hai:
```cpp
omp_set_schedule(omp_sched_dynamic, 4);     // run time par policy + chunk set
#pragma omp for schedule(runtime)           // jo set kiya woh use karo
```
Is se bina recompile kiye policy badal sakte hain.

## 4. Formulas
- **T1** = serial time (OpenMP ke baghair same loop), **Tp** = p threads ke saath time
- **Speedup S = T1 / Tp** (ideal S = p)
- **Efficiency E = S / p** (ideal 1.0 = 100%)
- **Load imbalance = max thread busy time / average busy time** (1.0 = perfect, 3.4 matlab ek thread average se 3.4 guna zyada busy)
- Time `omp_get_wtime()` se, har configuration **5 baar** chala kar average.

## 5. Hamare results (4-core test machine, 1000 tasks, 4 threads)

| Workload | static default | static chunk 1 | dynamic default(1) | dynamic 4 | guided default |
|---|---|---|---|---|---|
| random | S = 4.04 | 3.62 | 4.35 | 4.13 | 4.40 |
| increasing | **2.26** (imb 1.71) | 3.54 | 3.69 | 3.79 | 3.73 |
| skewed | **1.19** (imb 3.44) | 4.02 | 3.80 | **4.13** | **1.10** (imb 3.41) |

(Speedup 4 se thora upar aana measurement noise hai; 4 cores par ideal 4 hai.)

**Conclusions (viva mein yeh bolna):**
1. **Random** workload mein teeno almost barabar hain, kyun ke random mein har block ka total kaam average ho kar barabar ho jata hai.
2. **Increasing** workload mein static default kharab (S = 2.26): aakhri thread ko sab se heavy tasks milte hain. Dynamic/guided theek.
3. **Skewed** workload mein static default aur **guided bhi** kharab (S ~ 1.1-1.2). Saare heavy tasks shuru mein hain. Static ne woh sab thread 0 ko de diye. Guided ka **pehla chunk bara** hota hai (1000/4 = 250 tasks), is liye saare heavy tasks phir ek thread ko chale gaye. Dynamic ne chhote chunks diye, sab threads busy, S = 4.1.
4. **Chunk size**: chhota chunk (1, 4, 16) = better balance. Bara chunk (64) irregular kaam mein dynamic ko bhi kharab kar deta hai (64 tasks mein 50 heavy wale ek hi thread ko).
5. **8 threads** par 4 se zyada speedup nahi, kyun ke machine mein 4 cores hain (threads > cores = extra switching).
6. **Recommendation:** Irregular workloads ke liye **dynamic with small chunk (1-4)** sab se safe choice hai. Regular/uniform kaam ke liye static (sab se kam overhead).

GUI ki "Run Once" demo (best viva demo): skewed, static, chunk 0, 4 threads → ek bar bohat lamba (thread 0). Phir dynamic, chunk 4 → char barabar bars.

## 6. Code walkthrough (2 minute)
1. `makeWorkload()` tasks banata hai (`workload.h`).
2. `runSerial()` = T1.
3. `runParallel()`:
   - `omp_set_num_threads(p)` aur `omp_set_schedule(kind, chunk)`
   - `#pragma omp parallel` ke andar `#pragma omp for schedule(runtime) nowait`
   - har thread apna busy time, tasks, load private variables mein jama karta hai, aakhir mein apne slot `threadBusy[tid]` mein likhta hai (koi race condition nahi)
   - `reduction(+:sum)` taa ke compiler kaam delete na kare aur sum safe ho
4. `runExperiment()` 3 x 5 x 4 = 60 configurations, har ek 5 baar, CSV mein likhta hai.
5. `menu()` purana menu: Add Tasks, Assign & Execute, Show Status, Run Experiment, Reset.
6. `gui.py` sirf `./scheduler` ko subprocess se chalata hai aur CSV se graph/table dikhata hai (`plot_results.py`).

## 7. MPI hybrid (optional part)
`mpirun -np 2 ./mpi_hybrid skewed 1000 dynamic 4 2`
1. Rank 0 workload banata hai, `MPI_Scatterv` se har process ko tasks ka ek block bhejta hai.
2. Har process apne tasks OpenMP (`schedule(runtime)`) se chalata hai.
3. `MPI_Reduce` (MAX time, SUM checksum) aur `MPI_Gather` se results rank 0 par.

Interesting result: skewed mein Rank 0 ko 27432 load units, Rank 1 ko sirf 2774 mile, kyun ke MPI distribution static blocks mein hai. Yani process level par bhi wohi static wala problem aata hai. Andar OpenMP dynamic threads ko balance karta hai, lekin processes ke beech imbalance rehta hai.

## 8. Expected viva questions
- **OpenMP aur MPI mein farq?** OpenMP = shared memory, threads, ek machine. MPI = har process ki apni memory, messages (Send/Recv, Scatter, Reduce), cluster par bhi chal sakta hai.
- **schedule(runtime) kyun?** Taa ke policy aur chunk `omp_set_schedule()` se program chalte waqt badle, recompile na karna pare.
- **Dynamic hamesha best kyun nahi?** Har chunk lene par synchronization overhead. Regular (equal) kaam mein static sab se tez.
- **Guided skewed mein kyun fail hua?** Guided ka pehla chunk bohat bara hota hai (remaining / threads), aur saare heavy tasks shuru mein the.
- **Efficiency 8 threads par kam kyun?** 4 physical cores; extra threads ko CPU time share karna parta hai.
- **Load imbalance kaise measure kiya?** Har thread ka busy time `omp_get_wtime()` se, phir max / average.
- **Race condition kahan ho sakti thi?** Agar saare threads ek shared variable mein `+=` karte. Humne `reduction` aur per-thread slots use kiye.
- **Har config 5 baar kyun?** OS aur background programs se time mein noise aata hai, average zyada reliable hai.
- **Purane project se kya badla?** fork()/pthreads → OpenMP parallel for; sleep() → real CPU work; naya menu option "Run Scheduling Experiment"; CSV + graphs + GUI.
