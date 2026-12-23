# 🪨 AlanaOS — Mini OS Task Manager

![Language](https://img.shields.io/badge/C-C11-blue?logo=c&logoColor=white)
![Compiler](https://img.shields.io/badge/Compiler-GCC-orange?logo=gnu&logoColor=white)
![Operating Systems](https://img.shields.io/badge/Operating%20Systems-Processes%20%26%20Threads-green)
![Platform](https://img.shields.io/badge/Platform-Linux%20%7C%20macOS-lightgrey)
[![Website](https://img.shields.io/badge/Website-Live%20demo-3450d1)](https://kevoharvey.github.io/AlanaOS/)

**🌐 Try it in your browser: [kevoharvey.github.io/AlanaOS](https://kevoharvey.github.io/AlanaOS/)**

---

## 📌 Overview

**AlanaOS** is a small operating system task manager written in C. It creates processes and threads, shares work between them through a queue in shared memory, sends results back through pipes, and collects every process when it ends.

It was built in two phases, which come together in one final program:

| Part | What it covers | Main program |
| --- | --- | --- |
| **Phase 1** | Creating, running, waiting for and tracking processes | [`phase1_integrated.c`](Phase_1/phase1_integrated.c) |
| **Phase 2** | A shared task queue, pipes, threads and synchronization | [`phase2_integrated.c`](Phase_2/phase2_integrated.c) |
| **Final program** | Both phases combined into one mini OS | [`mini_os.c`](Final_Integration/mini_os.c) |

---

## 🌐 Interactive Website

The website shows each part as a board you can run, step through, and speed up or slow down:

| Page | What you see |
| --- | --- |
| [Phase 1](https://kevoharvey.github.io/AlanaOS/phase1.html) | Four child processes, from creation to collection, next to what the parent has on record |
| [Phase 2](https://kevoharvey.github.io/AlanaOS/phase2.html) | Two workers with two threads each, sleeping when the queue is empty and waking when work arrives |
| [Phase 3](https://kevoharvey.github.io/AlanaOS/phase3.html) | Five tasks sharing one CPU under FCFS, SJF and Round Robin, with the three timelines side by side |
| [Final program](https://kevoharvey.github.io/AlanaOS/) | Ten tasks shared between two workers with three threads each, plus an interactive task menu |

The pages are simulations that follow the C code. They don't run the C programs themselves.

The site is plain HTML, CSS and JavaScript in [`website/`](website), so you can also open `website/index.html` directly. Pushing a change in that folder to `main` updates the live site.

---

## 🚀 Features

* 🌱 **Processes created with `fork()` and replaced with `execvp()`**
* 👀 **Exit codes and signals collected with `waitpid()`, so no zombies are left**
* 📋 **A record for each process: PID, parent PID, status, exit code and signal**
* 📦 **A ten-slot first in, first out task queue in shared memory**
* 🧵 **Several worker threads in each worker process**
* 🔒 **Mutexes, semaphores and condition variables to keep shared data safe**
* 📨 **Results sent back to the parent through pipes**
* ✅ **A final check for missing or duplicate results**
* 🖥️ **An interactive menu for sum, factorial, word count and process list tasks**

---

## 🧩 Programs

### Final Program: Mini OS ⭐

The parent starts two worker processes with three threads each, then adds ten tasks to the shared queue. The threads take tasks, square the numbers, and send the results back through pipes. The parent checks every result, collects both workers, and prints `PASSED` if everything adds up.

```text
Parent ── tasks ───▶ Shared queue (10 slots)
  ▲                    │
  │                    ├──▶ Worker 1 (3 threads) ──┐
  │                    └──▶ Worker 2 (3 threads) ──┤
  │                                                │
  └──────────── results through pipes ─────────────┘
```

Details: [final integration documentation](Final_Integration/docs/final_integration_documentation.md)

### Phase 1: Processes

| Program | What it shows |
| --- | --- |
| [Task 01](Phase_1/Tasks/task_01_process_creation.c) | Creating child processes with `fork()` |
| [Task 02](Phase_1/Tasks/task_02_process_execution.c) | Running another program with `execvp()` |
| [Task 03](Phase_1/Tasks/task_03_process_synchronization.c) | Waiting for children with `waitpid()` |
| [Task 04](Phase_1/Tasks/task_04_process_tracking.c) | Keeping a status record for each process |
| [Phase 1 integrated](Phase_1/phase1_integrated.c) | All of the above: one child succeeds, one returns an error, one is ended by a signal, and one asks for a program that doesn't exist |

Details: [Phase 1 documentation](Phase_1/docs/phase1_documentation.md)

### Phase 2: Threads and Shared Work

| Program | What it shows |
| --- | --- |
| [Task 01](Phase_2/Tasks/task_01_shared_task_queue.c) | A first in, first out task queue |
| [Task 02](Phase_2/Tasks/task_02_ipc_communication.c) | Sending tasks and results through pipes |
| [Task 03](Phase_2/Tasks/task_03_worker_threads.c) | Running tasks in worker threads |
| [Task 04](Phase_2/Tasks/task_04_mutex_semaphore.c) | Protecting shared data with a mutex and a semaphore |
| [Task 05](Phase_2/Tasks/task_05_worker_synchronization.c) | Several threads sharing one queue safely |
| [Phase 2 integrated](Phase_2/phase2_integrated.c) | All of the above: two worker processes with two threads each share one queue |

Details: [Phase 2 code documentation](Phase_2/docs/phase2_code_documentation.md)

### Demos

These smaller programs each show one idea on their own. The three below are the main ones.

#### Batch Monitor

Starts three tasks, checks on them every 0.2 seconds, and prints a final report.

| Task | Command | Expected Outcome |
| --- | --- | --- |
| **1** | `echo "Task is executing successfully!"` | Completed (exit code `0`) |
| **2** | `sh -c "exit 1"` | Failed (exit code `1`) |
| **3** | `sh -c "kill -TERM $$"` | Terminated (signal `SIGTERM`) |

> ⚠️ **Note:** One task fails and one is terminated on purpose, so this program's exit code of `1` is expected.

#### Interactive Menu

Creates a new worker (child) process for every task you choose, and exchanges task information with it through pipes:

```text
               request pipe
  Parent ──── TaskRequest ───▶ Worker
         ◀─── TaskResult ────
               result pipe
```

Each worker has its own request pipe and result pipe. The parent sends the task and its input through the request pipe. The worker runs the task and sends the result back through the result pipe. The menu comes back without waiting for the worker to finish. Each time the menu is shown, the parent collects the workers that have finished, reads each one's result, and prints its exit code.

#### Task Monitor

Starts two child processes, one that succeeds and one that fails, and prints the status of each.

---

## ⌨️ Interactive Menu Inputs

| Option | Task | Accepted Input | Example | Result |
| --- | --- | --- | --- | --- |
| **1** | Sum from 1 to N | A positive whole number | `100` | `5050` |
| **2** | Factorial | A whole number from 0 to 20 | `5` | `120` |
| **3** | Word Count | Path to a text file | `data/word_count_sample.txt` | `14` words |
| **4** | Process List | None | | Runs `ps` with `execvp()` to show PID, PPID, and state |
| **0** | Exit | None | | Waits for all children, then exits |

Up to **64 child processes** can be running at the same time.

---

## 🔬 How the Final Program Works

```text
Parent Creates the Shared Queue, Semaphores and Pipes
     ↓
Two Workers Created with fork() and execvp()
     ↓
Each Worker Starts Three Threads
     ↓
Parent Adds Ten Tasks to the Queue
     ↓
Threads Take Tasks and Compute Results
     ↓
Results Sent to Parent Through Pipes
     ↓
Threads Exit and Are Joined
     ↓
Parent Collects Both Workers with waitpid()
     ↓
Results Checked and Summary Printed
```

The worker threads start while the parent is adding tasks, so these steps overlap and the order of some lines changes from run to run.

---

## 🛠️ Technology Stack

| Area | Used |
| --- | --- |
| **Language** | C (C11) |
| **Processes** | `fork()`, `execvp()`, `waitpid()`, `getpid()`, `getppid()` |
| **Communication** | `pipe()`, `read()`, `write()`, `shm_open()`, `mmap()` |
| **Threads** | `pthread_create()`, `pthread_join()` |
| **Synchronization** | Mutexes, condition variables, named semaphores (`sem_open()`) |
| **Website** | HTML, CSS, JavaScript, GitHub Pages |
| **Tools** | GCC, Make, Git, GitHub Actions |

---

## 📌 Prerequisites

Before running the programs, make sure you have:

* Linux or macOS
* GCC
* Make
* Git

### Linux (Ubuntu / Debian)

```bash
sudo apt install build-essential git
```

### macOS

```bash
xcode-select --install
```

On macOS, the `gcc` command runs Apple Clang.

---

## 📥 Installation & Setup

### 1️⃣ Clone the Repository

```bash
git clone https://github.com/Kevoharvey/AlanaOS.git
```

```bash
cd AlanaOS
```

### 2️⃣ Build Everything with `make`

One command compiles every program in the project into `bin/`:

```bash
make
```

```text
bin/
├── phase1/   task_01_process_creation … task_04_process_tracking, phase1_integrated
├── phase2/   task_01_shared_task_queue … task_05_worker_synchronization, phase2_integrated
├── final/    mini_os
└── demos/    alanaos, child_process_tasks, task_monitoring, sync_workers, worker_threads
```

| Command | What it does |
| --- | --- |
| `make phase1` / `make phase2` / `make final` / `make demos` | Build one group only |
| `make test` | Run every Phase 1, Phase 2 and final program and print PASS or FAIL for each |
| `make clean` | Delete `bin/` |

### 3️⃣ Run a Program

Run these from the `AlanaOS` folder.

**Final program**

```bash
./bin/final/mini_os
```

**Phase 1**

```bash
./bin/phase1/phase1_integrated
```

**Phase 2**

```bash
./bin/phase2/phase2_integrated
```

**Interactive Menu**

```bash
./bin/demos/child_process_tasks
```

**Batch Monitor**

```bash
./bin/demos/alanaos
```

**Task Monitor**

```bash
./bin/demos/task_monitoring
```

### Compile Without `make`

Any program can also be compiled by hand. For example, the final program:

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic Final_Integration/mini_os.c -o Final_Integration/mini_os -pthread
```

On older Linux systems, add `-lrt` at the end if the linker can't find `shm_open`.

---

## 📊 Sample Output

Process IDs change on every run, and the order of some lines may differ.

### Final Program

```text
=== AlanaOS Mini OS Task Manager ===
[Main] Worker process 1 started: PID 6562, PPID 6561.
[Child 1] PID 6562, PPID 6561; execvp() worker mode.
[Main] Worker process 2 started: PID 6563, PPID 6561.
[Main] Submitted task 1 (square task 1).
...
[Worker thread 3 | PID 6562] Processing task 2.
...
[Result] Task 2 | Worker PID 6562 | Thread 3 | Result 1000004000004 | COMPLETED
...

=== Final Integration Summary ===
Tasks submitted: 10
Tasks completed: 10
Results received through pipes: 10
Duplicate results: 0 | Missing task IDs: 0
Worker 1: PID 6562 | PPID 6561 | Status COMPLETED | Exit code 0 | Signal 0 | Collected YES
Worker 2: PID 6563 | PPID 6561 | Status COMPLETED | Exit code 0 | Signal 0 | Collected YES
Worker threads created: 6/6 | joined: 6/6
Queue empty: YES
Overall system status: PASSED
```

### Batch Monitor

```text
========================================
          Alana
========================================

[PARENT] Monitor PID: 1596 | Parent PID (shell): 1580

[INFO] Creating child processes...

[STARTED] Task 1 | PID: 1597 | Parent PID: 1596
[STARTED] Task 2 | PID: 1598 | Parent PID: 1596

[MONITOR] Parent 1596 is monitoring 3 child process(es)...

[STARTED] Task 3 | PID: 1599 | Parent PID: 1596
Task is executing successfully!
[COMPLETED] PID: 1597 | Exit Code: 0
[FAILED] PID: 1598 | Exit Code: 1
[TERMINATED] PID: 1599 | Signal: 15

========================================
             FINAL REPORT
========================================
Parent PID        : 1596
Total Tasks       : 3
Started Tasks     : 3
Finished Tasks    : 3
Successful Tasks  : 1
Failed Tasks      : 1
Terminated Tasks  : 1
Monitoring Status : Completed

[MONITOR] All child processes have been collected.
========================================
```

### Task Monitor

```text
Monitor parent PID 1600

Task 1 | PID 1601 | Running (created by parent 1600)
Task 1 | child PID 1601 | parent PID 1600 | exiting with code 0
Task 2 | PID 1602 | Running (created by parent 1600)
Task 2 | child PID 1602 | parent PID 1600 | exiting with code 1

Final task statuses
Task 1 | PID 1601 | Completed (exit code 0)
Task 2 | PID 1602 | Failed (exit code 1)
```

### Interactive Menu (IPC and Process List)

```text
Parent 4200 created worker 4201 for task 1 (SUM).
Parent 4200 sent task 1 to worker 4201 through the request pipe.
Worker 4201 received task 1 (SUM) from parent 4200 through the request pipe.
Parent 4200 received from worker 4201 through the result pipe (task 1, SUM): sum from 1 to 100 = 5050
Parent 4200 collected child 4201 (task 1, SUM): COMPLETED, exit code 0.
...
Parent 4200 created child 4202 for task 2 (PROCESS_LIST).
Child 4202 started task 2 (PROCESS_LIST). Parent PID: 4200
Child 4202: replacing itself with 'ps' using execvp().

    PID    PPID STAT COMMAND
   4200    4180 S+   child_process_t
   4202    4200 R+   ps
Parent 4200 collected child 4202 (task 2, PROCESS_LIST): COMPLETED, exit code 0.
```

A full Interactive Menu session is in [`docs/expected_output.txt`](docs/expected_output.txt).

---

## 🌿 Git Workflow

The repository uses the `main` branch.

### Pull the latest changes

```bash
git pull origin main
```

### After making changes

```bash
git add .
```

```bash
git commit -m "Describe your change"
```

```bash
git push origin main
```

---

## 📂 Project Structure

```text
AlanaOS/
│
├── Phase_1/
│   ├── Tasks/                   task_01 to task_04
│   ├── docs/
│   └── phase1_integrated.c
│
├── Phase_2/
│   ├── Tasks/                   task_01 to task_05
│   ├── docs/
│   └── phase2_integrated.c
│
├── Final_Integration/
│   ├── docs/
│   └── mini_os.c                the final program
│
├── src/                         demo programs
│   ├── batch_monitor/
│   ├── interactive_demo/
│   ├── synchronization/
│   ├── task_monitoring/
│   ├── Shared_Task_Queue.zip
│   └── worker_threads.c
│
├── website/                     interactive website
│   ├── index.html
│   ├── phase1.html
│   ├── phase2.html
│   └── ...                      styles and scripts
│
├── .github/workflows/pages.yml  publishes the website
├── data/                        sample text files
├── docs/                        demo documentation and sample output
├── include/
├── bin/                         created by make, not committed
├── Makefile
└── README.md
```

---

## 🪨 Project Vision

AlanaOS turns operating system ideas into small programs you can run, read, and change. They start with one parent and one child, and end with processes and threads sharing work safely.

---
