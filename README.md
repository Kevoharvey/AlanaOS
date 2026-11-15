# 🪨 Alana

### A small Linux task manager built on solid fundamentals.

🚧 **Project status**

![Status: In Progress](https://img.shields.io/badge/Status-In%20Progress-yellow)


## 🧰 Planned Tech Stack

[![Language: C](https://img.shields.io/badge/Language-C-A8B9CC?logo=c&logoColor=white)](https://www.open-std.org/jtc1/sc22/wg14/)
[![Platform: Linux](https://img.shields.io/badge/Platform-Linux-FCC624?logo=linux&logoColor=black)](https://www.kernel.org/)
[![Threads: POSIX](https://img.shields.io/badge/Threads-POSIX%20threads-007396)](https://pubs.opengroup.org/onlinepubs/9799919799/)
[![IPC: Pipes](https://img.shields.io/badge/IPC-Pipes-7C3AED)](https://pubs.opengroup.org/onlinepubs/9799919799/)
[![Scheduling: FCFS](https://img.shields.io/badge/Scheduling-FCFS-2563EB)](#operating-systems-concepts)
[![Interface: CLI](https://img.shields.io/badge/Interface-CLI-475569)](#planned-features)

## 💡 About Alana

Alana is a task management application that will accept Linux programs and their arguments, place them in a shared queue, and run them in real child processes. Users will be able to follow each task from submission to completion and review its output and execution statistics.

We chose the name **Alana** for its association with “Little Rock” a fitting name for a small task manager built on solid fundamentals.

## ✨ Planned Features

- 📥 Submit programs and their arguments for execution.
- 🗑️ Remove tasks that are still queued.
- ⚙️ Run multiple tasks concurrently through a configurable worker pool.
- 👀 Monitor task IDs, process IDs, and queued, running, completed, or failed states.
- 📝 Capture program output, save execution logs, and generate completion reports.
- ⏱️ Report waiting time and turnaround time for each task.

## 🏗️ How It Will Work

The main Alana process will manage the command-line interface, shared queue, and worker threads. Each worker will take the next queued task, launch its program in a child process, and monitor it through completion.

```mermaid
flowchart LR
    User[Terminal input] --> Queue[Shared FCFS queue]
    Queue --> Workers[Worker threads]
    Workers --> Child[Linux child processes]
    Workers -.-> Memory[Per-task memory tracking]
    Child -->|Output through pipes| Files[Task records and files]
    Child -->|Collected exit status| Files
    Files --> Report[Execution report]

    classDef blue fill:#DBEAFE,stroke:#2563EB,color:#172554
    classDef teal fill:#CCFBF1,stroke:#0F766E,color:#134E4A
    classDef violet fill:#EDE9FE,stroke:#7C3AED,color:#2E1065
    classDef pink fill:#FCE7F3,stroke:#BE185D,color:#500724
    classDef green fill:#DCFCE7,stroke:#15803D,color:#14532D
    classDef amber fill:#FEF3C7,stroke:#B45309,color:#451A03

    class Queue blue
    class Workers teal
    class Child violet
    class Memory pink
    class Files green
    class Report amber
```

Pipes will also carry task input to programs that read standard input. Alana will read saved task records to generate the final report.

## 🧠 Operating System Concepts

| Concept | Planned implementation |
| --- | --- |
| **Processes** | A parent process coordinates tasks, and child processes run submitted programs. |
| **System calls** | Linux system calls create child processes, execute programs, and collect termination status. |
| **IPC** | Pipes carry task input, standard output, and standard error. |
| **Threads** | At least two concurrent POSIX worker threads take tasks from the shared queue. |
| **Synchronization** | Mutexes protect shared data, and a condition variable wakes idle workers. |
| **Scheduling** | First-Come, First-Served determines the order in which workers take queued tasks. Linux schedules CPU execution. |
| **Memory management** | Dynamic task records and output buffers are allocated and freed, with bytes tracked per task. |
| **Storage** | Files persist task records, logs, and results for reporting. |

## 🗺️ Development Roadmap

- [ ] **Phase 1 — Processes and System Calls**  
  Launch submitted programs, track their PIDs, and collect exit status.
- [ ] **Phase 2 — IPC, Threads, and Synchronization**  
  Add the shared queue, worker pool, synchronized access, and input/output pipes.
- [ ] **Phase 3 — Scheduling, Memory, and Storage**  
  Add FCFS dispatch, memory tracking, and persistent file reading and writing.
- [ ] **Phase 4 — Integration and Reporting**  
  Test the complete workflow and generate execution reports.

## ⏱️ Execution Statistics

Each task record will include submission, launch, and completion timestamps.

| Metric | Calculation |
| --- | --- |
| **Waiting time** | Launch time − submission time |
| **Turnaround time** | Completion time − submission time |

## 🐧 Development Environment

- Linux for development and execution.
- C as the primary implementation language.
- A C compiler and POSIX thread support.
- A terminal for submitting tasks and reviewing their status.

Build both C files into one program:

```sh
cc -std=c11 -Wall -Wextra -Wpedantic main.c process_execution.c -o alana
./alana
```

`main.c` starts and monitors the tasks. `process_execution.c` creates each
child process and runs its program using `execvp()`. `process_execution.h`
connects the two files.

The current prototype runs three example tasks: one succeeds, one exits with
code 1, and one ends with SIGTERM. The final report should show three finished
tasks: one successful, one failed, and one terminated. The program returns 1
because the examples deliberately include failures; it returns 0 when all
tasks succeed. A program that cannot be started is reported with exit code 127.

To try other programs, edit the `tasks` array in `main.c`. End each argument
list with `NULL`, and update `NUM_TASKS` if you change the number of tasks.
Each task currently has room for four entries, including the final `NULL`.
The queue, worker threads, pipes, and saved reports are still planned.

## 🎓 Project Information

| | |
| --- | --- |
| **Category** | Mini OS Task Manager |
| **Course** | CSE233 — Operating Systems |
| **University** | Galala University |
| **Instructor** | Dr. Amr Hefny Muhammad |
| **Team** | 12 |

## 👥 Contributors

- Youssef Taha
- Kevin Harvey
- Omar Darwish
- Manar Mahmoud
- Mai Nabih
