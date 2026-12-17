# 🪨 AlanaOS — Mini OS Task Manager

![Language](https://img.shields.io/badge/C-C11-blue?logo=c&logoColor=white)
![Compiler](https://img.shields.io/badge/Compiler-GCC-orange?logo=gnu&logoColor=white)
![Operating Systems](https://img.shields.io/badge/Operating%20Systems-Processes-green)
![Platform](https://img.shields.io/badge/Platform-Linux%20%7C%20macOS-lightgrey)

---

## 📌 Overview

**AlanaOS** is a command-line task manager written in C. It shows how a parent process creates child processes, exchanges task information with them through pipes, lets them run on their own, and collects the way each one ends.

It includes three small programs: a **Batch Monitor**, an **Interactive Menu**, and a **Task Monitor**.

> ⚠️ **Note:** The Batch Monitor runs one task that fails and one that is terminated on purpose, so its exit code of `1` is expected.

---

## 🎯 Goal

The goal of AlanaOS is to make the **process lifecycle** easy to see: creating a process, running a task inside it, waiting for it, and reading its final status.

---

## 🚀 Features

* 🌱 **Child process creation with `fork()`**
* ⚙️ **Command execution with `execvp()`**
* 👀 **Non-blocking monitoring with `waitpid()` and `WNOHANG`**
* 📨 **Task requests and results exchanged through pipes (IPC)**
* 🚦 **Detection of completed, failed, and terminated tasks**
* 📋 **Final report with task counts**
* 🖥️ **Interactive menu for choosing tasks**
* 🧮 **Sum, factorial, word count, and process list tasks**
* 🧹 **Finished children collected so no zombies are left**
* 🛡️ **Input validation for menu choices and numbers**

---

## 🧩 Programs

### Batch Monitor ⭐

Starts three tasks, checks on them every 0.2 seconds, and prints a final report.

| Task | Command | Expected Outcome |
| --- | --- | --- |
| **1** | `echo "Task is executing successfully!"` | Completed (exit code `0`) |
| **2** | `sh -c "exit 1"` | Failed (exit code `1`) |
| **3** | `sh -c "kill -TERM $$"` | Terminated (signal `SIGTERM`) |

### Interactive Menu

Creates a new worker (child) process for every task you choose, and exchanges task information with it through pipes:

```text
               request pipe
  Parent ──── TaskRequest ───▶ Worker
         ◀─── TaskResult ────
               result pipe
```

Each worker has its own request pipe and result pipe. The parent sends the task and its input through the request pipe. The worker runs the task and sends the result back through the result pipe. The menu comes back without waiting for the worker to finish. Each time the menu is shown, the parent collects the workers that have finished, reads each one's result, and prints its exit code.

### Task Monitor

Starts two child processes, one that succeeds and one that fails, and prints the status of each.

---

## ⌨️ Menu Inputs

| Option | Task | Accepted Input | Example | Result |
| --- | --- | --- | --- | --- |
| **1** | Sum from 1 to N | A positive whole number | `100` | `5050` |
| **2** | Factorial | A whole number from 0 to 20 | `5` | `120` |
| **3** | Word Count | Path to a text file | `data/word_count_sample.txt` | `14` words |
| **4** | Process List | None | | Runs `ps` with `execvp()` to show PID, PPID, and state |
| **0** | Exit | None | | Waits for all children, then exits |

Up to **64 child processes** can be running at the same time.

---

## 🔬 Process Workflow

```text
Parent Process Starts
     ↓
Task Selected
     ↓
Child Created with fork()
     ↓
Task Sent to Child Through a Pipe (Interactive Menu)
     ↓
Child Runs the Task
     ↓
Result Sent to Parent Through a Pipe (Interactive Menu)
     ↓
Child Exits or Is Terminated
     ↓
Parent Collects Status with waitpid()
     ↓
Result Reported
```

---

## 🛠️ Technology Stack

### Programming Language

* C (C11)

### System Calls

* `fork()`
* `execvp()`
* `waitpid()`
* `getpid()` and `getppid()`
* `pipe()`, `read()`, `write()` and `close()`

### Development

* GCC
* Git
* GitHub

---

## 📌 Prerequisites

Before running the programs, make sure you have:

* Linux or macOS
* GCC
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

Run any of them directly, for example `./bin/phase2/phase2_integrated`. Other targets:

| Command | What it does |
| --- | --- |
| `make phase1` / `make phase2` / `make final` / `make demos` | Build one group only |
| `make test` | Run every Phase 1, Phase 2 and final program and print PASS/FAIL for each |
| `make clean` | Delete `bin/` |

To compile a single program by hand instead, use the commands below.

### Compile the Programs Individually

Run these commands from the `AlanaOS` folder.

**Batch Monitor**

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic src/batch_monitor/main.c src/batch_monitor/process_execution.c -o alanaos
```

**Interactive Menu**

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic src/interactive_demo/child_process_tasks.c -o child_process_tasks
```

**Task Monitor**

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic src/task_monitoring/task_monitoring.c -o task_monitoring
```

### 3️⃣ Run a Program

**Batch Monitor**

```bash
./alanaos
```

**Interactive Menu**

```bash
./child_process_tasks
```

**Task Monitor**

```bash
./task_monitoring
```

---

## 📊 Sample Output

Process IDs change on every run, and the order of some lines may differ.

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

A full session is in [`docs/expected_output.txt`](docs/expected_output.txt).

---

## 🌿 Git Workflow

The repository uses the `main` branch.

### Pull the latest changes

```bash
git pull origin main
```

### After making changes

```bash
git add README.md src include data docs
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
├── data/
│   └── word_count_sample.txt
│
├── docs/
│   ├── code_documentation.md
│   ├── expected_output.txt
│   └── interactive_demo.md
│
├── include/
│   └── process_execution.h
│
├── src/
│   ├── batch_monitor/
│   ├── interactive_demo/
│   ├── task_monitoring/
│   │
│   └── synchronization/                <-- NEW
│       └── sync_workers.c
│
├── bin/                                (created by make, not committed)
├── .gitignore
├── Makefile
├── PROCESS_MANAGEMENT.md
├── README.md
├── Shared_Task_Queue.zip
└── worker_threads.c
```

---

## 🪨 Project Vision

AlanaOS turns operating system ideas into small programs you can run, read, and change. Each one focuses on what happens between a parent process and its children.

---
