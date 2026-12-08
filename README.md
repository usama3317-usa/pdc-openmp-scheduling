# Effect of OpenMP Scheduling Policies on Irregular Workloads

**Team:** Muhammad Subhan (B-28668), Usama Rasheed (B-28739)
**Course:** Parallel & Distributed Computing, University of South Asia

Yeh project hamare purane **Process-Thread Load Balancer** (menu: Add Tasks, Assign & Execute, Show Status, Reset) ka next version hai. Ab `fork()` / `pthreads` ki jagah **OpenMP** use hota hai, aur hum compare karte hain ke **static, dynamic aur guided** scheduling irregular (unequal) tasks par kaisa perform karti hain.

---

## 1. Files (kaunsi file kya karti hai)

| File | Kaam |
|---|---|
| `workload.h` | Irregular workload generator (random / increasing / skewed) + `doWork()` jo real CPU kaam karta hai |
| `scheduler.cpp` | **Main OpenMP program.** Menu mode + experiment mode. Time, speedup, efficiency, imbalance nikalta hai aur CSV banata hai |
| `mpi_hybrid.cpp` | **Optional** MPI + OpenMP version (MPI_Scatterv, MPI_Reduce) |
| `plot_results.py` | CSV se graphs (matplotlib) banata hai |
| `gui.py` | **Simple GUI (Tkinter)**: buttons se program chalao, table aur graphs dekho |
| `Makefile` | `make` = build, `make mpi` = MPI version build |
| `run_all.sh` | Ek command mein sab kuch: build, 3 workloads ka experiment, graphs, MPI demo |
| `sample_results/` | Hamare test machine (4 cores) ke results aur graphs, sirf reference ke liye |
| `VIVA_GUIDE.md` | Viva ke liye simple explanation + expected questions |

---

## 2. Installation (WSL Ubuntu ke andar)

Aap ne Open MPI already install kar liya hai (`openmpi-bin libopenmpi-dev`). Ab baaki cheezein install karein. **Ubuntu terminal** kholein aur yeh chalayein:

```bash
sudo apt update
sudo apt install -y build-essential python3-tk python3-matplotlib
```

- `build-essential` = g++ aur make (OpenMP g++ ke saath already aata hai, `-fopenmp` flag se)
- `python3-tk` = GUI ke liye Tkinter
- `python3-matplotlib` = graphs ke liye

**Check karein sab theek hai:**

```bash
g++ --version
mpic++ --version
mpirun --version
python3 -c "import tkinter, matplotlib; print('GUI + graphs OK')"
echo | g++ -fopenmp -dM -E - | grep -i openmp     # _OPENMP print ho to OpenMP OK
```

> Note: `pip install` mat karein. Ubuntu 24.04 pip ko block karta hai; `apt` wale packages hi kaafi hain.

---

## 3. VS Code setup (WSL ke saath)

1. Windows par **VS Code** install karein.
2. VS Code mein Extensions se **"WSL"** (Microsoft) aur **"C/C++"** (Microsoft) install karein. Optional: **"Python"**.
3. Project folder WSL mein rakhein, jaise `~/pdc_project`:
   ```bash
   mkdir -p ~/pdc_project
   # zip ko Windows Downloads se copy karein (apna Windows username likhein):
   cp /mnt/c/Users/<WindowsUserName>/Downloads/pdc_openmp_project.zip ~/
   cd ~ && unzip pdc_openmp_project.zip -d pdc_project
   cd ~/pdc_project
   code .
   ```
   `code .` se VS Code WSL mode mein khul jayega (neeche left corner mein "WSL: Ubuntu" likha hoga).
4. VS Code mein terminal kholein: **Terminal > New Terminal** (yeh Ubuntu ka terminal hai). Saari commands yahin chalayein.

> Agar `unzip` nahi hai: `sudo apt install -y unzip`

---

## 4. Compile aur Run (step by step)

Project folder mein (`cd ~/pdc_project`):

### Step 1: Build
```bash
make            # scheduler banata hai   (g++ -O2 -fopenmp -Wall)
make mpi        # optional: mpi_hybrid banata hai (mpic++ -O2 -fopenmp)
```
Bina Makefile ke manually:
```bash
g++ -O2 -fopenmp -Wall -o scheduler scheduler.cpp
mpic++ -O2 -fopenmp -Wall -o mpi_hybrid mpi_hybrid.cpp
```

### Step 2: Menu mode (purane project jaisa)
```bash
./scheduler
```
```
===== OpenMP Load Balancer =====
1. Add Tasks                    -> pattern (random/increasing/skewed) aur number of tasks
2. Assign & Execute             -> policy, chunk, threads choose karo; har thread ka kaam dikhata hai
3. Show Status                  -> tasks, Large/Small count, last run
4. Run Scheduling Experiment    -> poora comparison, results/results_<pattern>.csv
5. Reset
0. Exit
```

### Step 3: Command mode (direct)
```bash
# Poora experiment: static/dynamic/guided x chunk {default,1,4,16,64} x threads {1,2,4,8}, har config 5 baar
./scheduler experiment skewed 1000 5 results/results_skewed.csv

# Sirf ek run, har thread ka load dekhne ke liye
./scheduler run skewed 1000 static 0 4 results/thread_loads.csv
./scheduler run skewed 1000 dynamic 4 4 results/thread_loads.csv
```

### Step 4: Graphs (report ke liye PNG)
```bash
python3 plot_results.py results/results_skewed.csv
# graphs: results/graphs/skewed_time.png, _speedup.png, _efficiency.png, _imbalance.png, _chunk_effect.png
```

### Step 5: Sab kuch ek command mein
```bash
chmod +x run_all.sh
./run_all.sh
```
(Hamari 4-core machine par ~2 minute laga.)

### Step 6: Optional MPI + OpenMP hybrid
```bash
make mpi
mpirun -np 2 ./mpi_hybrid skewed 1000 dynamic 4 2
#          ^ processes         pattern tasks policy chunk threads-per-process
```
Agar error aaye "not enough slots": `mpirun --oversubscribe -np 2 ./mpi_hybrid ...`

---

## 5. GUI chalana

WSL2 par Windows 11 (aur updated Windows 10) mein **WSLg** hota hai, is liye Linux GUI window seedha Windows par khulti hai.

```bash
cd ~/pdc_project
python3 gui.py
```

GUI mein:
1. **1. Build (make)** dabayein (ek baar).
2. Workload choose karein (random / increasing / skewed), Tasks = 1000, Repeats = 5.
3. **2. Run Experiment** dabayein. "Program output" tab mein live output aayega (~30 sec).
4. Khatam hone par **Graphs** tab khulega. "Graph" dropdown se: Execution time, Speedup, Efficiency, Load imbalance, Chunk size effect. "Chunk" dropdown se chunk size badlein.
5. **Table** tab mein saare numbers. Neeche status line mein **BEST** configuration likhi hoti hai.
6. **Single run**: Policy/Chunk/Threads choose karke **Run Once** dabayein. Har thread ne kitna kaam kiya, bar chart mein dikhega. (Skewed + static chunk 0 + 4 threads mein ek thread bohat zyada busy hota hai; dynamic 4 mein sab barabar.)
7. **Save PNG** se graph report ke liye save karein.

Screenshot: `sample_results/gui_screenshot.png`

**Agar GUI window na khule:**
- PowerShell mein `wsl --update` phir `wsl --shutdown`, Ubuntu dobara kholein.
- Check: `echo $DISPLAY` kuch print kare (jaise `:0`).
- Error `No module named tkinter` → `sudo apt install python3-tk`

---

## 6. Results kahan hain
- `results/results_<pattern>.csv` : columns `pattern, schedule, chunk, threads, time, speedup, efficiency, imbalance, serial_time`
- `results/thread_loads.csv` : last single run, har thread ka kaam
- `results/graphs/*.png` : report wale graphs

CSV ko Excel mein bhi khol sakte hain (Windows Explorer mein `\\wsl$\Ubuntu\home\<user>\pdc_project\results`).

---

## 7. Common problems

| Problem | Solution |
|---|---|
| `omp.h: No such file` | `sudo apt install build-essential` aur `-fopenmp` flag lagayein |
| `make: command not found` | `sudo apt install build-essential` |
| `mpic++: command not found` | `sudo apt install openmpi-bin libopenmpi-dev` |
| mpirun "not enough slots" | `--oversubscribe` add karein |
| Experiment bohat slow | GUI mein Repeats = 3 ya Tasks = 500 rakhein, ya `workload.h` mein `WORK_PER_UNIT` kam karein |
| 8 threads par speedup nahi barhti | Normal hai agar laptop mein 4 cores hain (`nproc` se check karein) |
