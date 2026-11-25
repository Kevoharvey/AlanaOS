# 🪨 AlanaOS — Mini OS Task Manager

![Language](https://img.shields.io/badge/C-C11-blue?logo=c&logoColor=white)
![Compiler](https://img.shields.io/badge/Compiler-GCC-orange?logo=gnu&logoColor=white)
![Operating Systems](https://img.shields.io/badge/Operating%20Systems-Processes-green)
![Platform](https://img.shields.io/badge/Platform-Linux%20%7C%20macOS-lightgrey)

---

## 📌 Overview

**AlanaOS** is a command-line task manager written in C. It shows how a parent process creates child processes, lets them run on their own, and collects the way each one ends.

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
* 🚦 **Detection of completed, failed, and terminated tasks**
* 📋 **Final report with task counts**
* 🖥️ **Interactive menu for choosing tasks**
* 🧮 **Sum, factorial, and word count tasks**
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

Creates a new child process for every task you choose. The menu comes back without waiting for the child to finish.

### Task Monitor

Starts two child processes, one that succeeds and one that fails, and prints the status of each.

---

## ⌨️ Menu Inputs

| Option | Task | Accepted Input | Example | Result |
| --- | --- | --- | --- | --- |
| **1** | Sum from 1 to N | A positive whole number | `100` | `5050` |
| **2** | Factorial | A whole number from 0 to 20 | `5` | `120` |
| **3** | Word Count | Path to a text file | `data/word_count_sample.txt` | `14` words |
| **0** | Exit | None | | Waits for all children, then exits |

One session can start up to **64 child processes**.

---

## 🔬 Process Workflow

```text
Parent Process Starts
     ↓
Task Selected
     ↓
Child Created with fork()
     ↓
Child Runs the Task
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

### 2️⃣ Compile the Programs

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

[INFO] Creating child processes...

[STARTED] Task 1 | PID: 1597
[STARTED] Task 2 | PID: 1598

[MONITOR] Parent is monitoring all processes...

[STARTED] Task 3 | PID: 1599
Task is executing successfully!
[COMPLETED] PID: 1597 | Exit Code: 0
[FAILED] PID: 1598 | Exit Code: 1
[TERMINATED] PID: 1599 | Signal: 15

========================================
             FINAL REPORT
========================================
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
Task 1 | PID 1601 | Running
Task 2 | PID 1602 | Running

Final task statuses
Task 1 | PID 1601 | Completed
Task 2 | PID 1602 | Failed
```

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
│   ├── expected_output.txt
│   └── interactive_demo.md
│
├── include/
│   └── process_execution.h
│
├── src/
│   ├── batch_monitor/
│   │   ├── main.c
│   │   └── process_execution.c
│   ├── interactive_demo/
│   │   └── child_process_tasks.c
│   └── task_monitoring/
│       └── task_monitoring.c
│
└── README.md
```

---

## 🪨 Project Vision

AlanaOS turns operating system ideas into small programs you can run, read, and change. Each one focuses on what happens between a parent process and its children.

---
