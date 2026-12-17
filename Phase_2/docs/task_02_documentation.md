# P2-02: IPC Communication Using Anonymous Pipes

## Objective

This program demonstrates two-way inter-process communication between one parent and two worker child processes. Each worker receives a task over its own parent-to-worker pipe, performs the requested calculation, and returns a result over its own worker-to-parent pipe. Worker 1 sums the integers from 1 through 10; Worker 2 calculates 6 factorial.

The implementation uses only processes and anonymous pipes. It does not use threads, mutexes, semaphores, shared memory, or the P2-01 queue.

## IPC and Pipes

**Inter-process communication (IPC)** is the exchange of information between separate processes. A child created with `fork()` has its own address space, so ordinary variables are not a general channel for returning later changes to the parent. IPC provides a defined way to exchange data and coordinate work.

A **pipe** is a byte stream exposed through two file descriptors. One descriptor is used to read bytes and the other to write bytes. An **anonymous pipe** is created with `pipe()` and is normally used by related processes, such as a parent and its children. The descriptors are inherited across `fork()`.

This program creates two pipes for each worker, all before the first `fork()`:

| Pipe | Writer | Reader | Purpose |
|---|---|---|---|
| Request pipe | Parent | Assigned worker | Sends one `TaskMessage` |
| Response pipe | Assigned worker | Parent | Returns one `ResultMessage` |

The parent sends different task IDs and operations to the two workers. A worker prints its PID and PPID, reads and validates its complete task, calculates the result, writes a result structure, closes its response descriptor, and exits. The parent reads each worker's dedicated response channel, checks the task ID, worker PID, success flag, and expected answer, then collects every child with `waitpid()`.

## Messages and Calculations

`TaskMessage` contains `task_id`, `task_type`, and `input_value`. The worker validates the ID and operation and checks that the input is in the supported range before calculating.

`ResultMessage` contains `task_id`, `worker_pid`, `result`, and `success_status`. The worker PID lets the parent confirm which child produced the message; the task ID links the answer to the assigned request.

The assigned examples are:

| Worker | Task ID | Operation | Input | Expected result |
|---|---:|---|---:|---:|
| 1 | 101 | SUM from 1 through input | 10 | 55 |
| 2 | 102 | FACTORIAL | 6 | 720 |

Priority and scheduling are not part of this task.

## Reading, Writing, and Complete Transfers

`write(fd, buffer, size)` sends bytes through a descriptor. `read(fd, buffer, size)` receives available bytes. A successful call can transfer fewer bytes than requested, so the program does not assume one call transfers a whole structure.

`write_full()` loops until all requested bytes are sent or an error occurs. `read_full()` loops until it has the full message, sees EOF, or encounters an error. Both retry when interrupted with `EINTR`. They distinguish a clean EOF before any bytes from an incomplete, truncated message. The parent ignores `SIGPIPE` so a broken response channel becomes a reported `write()` error instead of terminating the process without cleanup.

The message structures are exchanged between processes created by the same executable on the same machine. This demonstration does not define a portable wire format for unrelated programs or machines.

## File Descriptors, `close()`, and EOF

Each process receives copies of all pipe descriptors that existed at `fork()`. Every process must close ends it does not use:

- The parent closes every request read end and response write end.
- Each worker closes its own request write end and response read end.
- Each worker closes both ends of every other worker's pipes.
- After sending a task, the parent closes that request pipe's write end.
- After returning its result, the worker closes its response write end.
- The parent closes response read ends after reading results and EOF.

Closing unused ends is necessary for correct EOF behavior. A pipe reader sees **EOF** only after all open descriptors referring to that pipe's write end have been closed and the buffered bytes have been consumed. In this program, each worker checks for request EOF after its task, and the parent checks for response EOF after each result.

Pipes are blocking by default. A `read()` on an empty pipe waits while a writer remains open. A `write()` can wait if the pipe buffer is full. Deadlocks can happen when processes wait for input while keeping an unused write end open, when both sides wait to read before either writes, or when a parent waits for children before draining a full response pipe. This program sends small requests first, closes each request writer, reads each response before waiting, and closes all unused ends.

## Function-by-Function Explanation

- `initialize_channels()` sets all descriptor slots and process state to safe initial values.
- `create_worker_pipes()` creates a dedicated request pipe and response pipe per worker before forking.
- `read_full()` assembles a complete structure despite short reads and interruptions; it reports EOF and truncated messages separately.
- `write_full()` writes a complete structure despite short writes and interruptions.
- `close_descriptor()` closes one valid descriptor and marks the slot closed to prevent accidental reuse.
- `close_all_descriptors()` is cleanup for pipe setup failure and final cleanup.
- `close_unused_child_descriptors()` keeps only a worker's request read end and response write end open in that child.
- `close_unused_parent_descriptors()` closes the pipe ends reserved for workers in the parent.
- `validate_task()` checks task ID, operation, and input range.
- `task_type_name()` converts an operation value to readable text.
- `execute_task()` performs the sum or factorial requested by a validated task.
- `observe_eof()` checks whether the other side closed its write end after the expected message.
- `worker_process()` receives, validates, and executes one task, returns a result, closes descriptors, and exits with success or failure.
- `collect_worker()` retries `waitpid()` after `EINTR`, records the child's termination, and reports its exit status.
- `report_test()` prints one PASS/FAIL result and updates the run counters.
- `parent_pipe_ends_closed()` verifies the parent's descriptor slots are closed.
- `main()` configures `SIGPIPE` handling, creates pipes and children, sends tasks, receives and validates results, waits for children, prints test results, and returns a failing process status if any check failed.

## Error Handling and Cleanup

The program calls `perror()` when `pipe()`, `fork()`, `read()`, `write()`, `close()`, `waitpid()`, or signal setup fails. `read_full()`, `write_full()`, and `collect_worker()` retry `EINTR`. EOF before a message, partial structures, unexpected extra bytes, unsuccessful worker results, mismatched IDs/PIDs/results, and non-successful child exits are treated as failures. The parent attempts to close pipe descriptors and collect every successfully created child.

`waitpid()` reaps a child after it terminates. The parent waits for each created child and reports its exit status, preventing worker zombies from remaining after normal completion.

## Pipe IPC Compared with Shared Memory

With a pipe, a process writes bytes and another process reads them through descriptors. The kernel transfers and buffers those bytes. With shared memory, processes access the same mapped memory region, which can avoid copying data but generally requires separate synchronization to prevent conflicting access. This task uses pipes only; shared memory is outside its scope.

## Compile and Run

From the repository root in Ubuntu/WSL:

```sh
gcc -Wall -Wextra -std=c11 Phase_2/Tasks/task_02_ipc_communication.c -o task_02_ipc
./task_02_ipc
```

The compilation command should produce no warnings or errors. A successful run exits with status 0 and prints both worker results, EOF observations, child collection messages, and a test summary showing all checks passed. PIDs and the order of interleaved parent/worker messages vary between runs.

Example of the key runtime values:

```text
[WORKER 1] Received Task ID: 101 | Type: SUM | Input: 10
[WORKER 2] Received Task ID: 102 | Type: FACTORIAL | Input: 6
[PARENT] Received Worker 1 result | Task ID: 101 | PID: <worker-1-pid> | Result: 55 | Success: 1
[PARENT] Received Worker 2 result | Task ID: 102 | PID: <worker-2-pid> | Result: 720 | Success: 1
[TEST SUMMARY] Passed: 14/14 | Failed: 0 | System errors: 0
```

## Test Record

Tested on Ubuntu WSL from the repository root:

- Compile command: `gcc -Wall -Wextra -std=c11 Phase_2/Tasks/task_02_ipc_communication.c -o task_02_ipc`
- Compilation: **PASSED**, exit status 0; no warnings or errors were printed.
- Run command: `./task_02_ipc`
- Execution: **PASSED**, exit status 0.
- Observed parent PID: 2945; Worker 1 PID: 2960; Worker 2 PID: 2961. Both workers printed PPID 2945.
- Both complete request structures were received, and both workers observed request EOF after the parent closed its write ends.
- The parent received Task 101 from PID 2960 with result 55 and Task 102 from PID 2961 with result 720; both success flags were 1. The parent observed response EOF on both response pipes.
- `waitpid()` collected both workers with exit status 0. The run reported no deadlock and no remaining zombies.
- Runtime test summary: **14/14 passed**, 0 failed, 0 system errors. Checks covered pipe creation, both forks and distinct PIDs, task sends and complete results, task/PID/result matching, both calculations, independent worker channels, request and response EOF, child collection, descriptor closure, and completion without deadlock.

## Viva Questions and Answers

1. **What is IPC?** — IPC is a way for separate processes to exchange data or coordinate work.
2. **Why do processes need IPC?** — Each process has its own memory, so IPC provides a communication channel between them.
3. **What is a pipe?** — A pipe is a kernel-managed byte stream accessed through file descriptors.
4. **What is an anonymous pipe?** — It is a pipe created with `pipe()` and commonly shared with related processes through `fork()`.
5. **How does this program send a task to a worker?** — The parent writes a `TaskMessage` to that worker's request pipe.
6. **How does a worker return its answer?** — It writes a `ResultMessage` to its dedicated response pipe.
7. **Why are there two pipes per worker?** — A normal pipe carries bytes in one direction, so separate pipes provide request and response directions.
8. **What does `pipe()` return?** — It fills an array with a read descriptor and a write descriptor, or returns `-1` on failure.
9. **What is a file descriptor?** — It is a small process-local integer handle used to access an open file or pipe end.
10. **What is the difference between `read()` and `write()`?** — `read()` receives bytes; `write()` sends bytes.
11. **Why can a single `read()` be insufficient?** — It may return fewer bytes than requested, even when no error occurred.
12. **Why can a single `write()` be insufficient?** — It may accept fewer bytes than requested, so the remainder must be written.
13. **How does the program handle `EINTR`?** — Its complete-transfer helpers and wait routine retry the interrupted operation.
14. **What is EOF on a pipe?** — It means no write descriptors remain open and all buffered data has been consumed.
15. **Why must unused pipe ends be closed?** — An unused write end can prevent the reader from seeing EOF; unused ends also waste descriptors.
16. **What is a pipe deadlock?** — It is a situation where processes wait indefinitely for pipe activity that cannot happen.
17. **Are pipes blocking here?** — Yes. A read can wait for data or EOF, and a write can wait for buffer space.
18. **What does `fork()` do?** — It creates a child process that inherits copies of the parent's open descriptors.
19. **What do PID and PPID mean?** — PID identifies a process; PPID identifies its parent process.
20. **What does `waitpid()` do?** — It waits for a specified child and collects its termination status.
21. **How does `waitpid()` help prevent zombies?** — Collecting the child's status reaps it from the process table.
22. **What does the task validation check?** — It checks the task ID, supported operation, and valid input range.
23. **What do the two workers calculate?** — One sums 1 through 10 to get 55; the other calculates 6 factorial to get 720.
24. **How does the parent match a result to its task?** — It compares the task ID and worker PID and checks the success flag and expected result.
25. **How does a pipe differ from shared memory?** — A pipe transfers bytes through the kernel; shared memory maps a common region that usually needs synchronization.
26. **Why is `SIGPIPE` ignored in the parent?** — A closed reader then produces a `write()` error that can be reported and cleaned up instead of killing the process immediately.

