# Phase 3 – Task 04: File Storage

Everything a program keeps in memory is lost when it ends. The program in `task_04_file_storage.c` saves its task information, execution logs and results to text files, so they can still be read afterwards.

It goes through 10 tasks in sequence. Each task squares a number, except task 5, which is marked as failed on purpose to show how a failure is stored.

### Files written

| File | What it stores |
| --- | --- |
| `data/phase3_task_records.txt` | The task's ID, name, input and status, once for each status it goes through |
| `data/phase3_execution_logs.txt` | A line with the date and time for each step |
| `data/phase3_task_results.txt` | The result, exit value and final status of each task |

The files are opened in append mode (`"a"`), so each run adds to the end and earlier runs are kept. Git ignores all three files.

### Data structures

- `Task` stores the task ID, input number, status and name.
- `TaskStatus` is `TASK_PENDING`, `TASK_RUNNING`, `TASK_COMPLETED` or `TASK_FAILED`. `status_name()` turns it into text for the files.

### How it works

1. `main()` opens the three files with `fopen()`.
2. Each task is saved as pending, then as running. `save_task()` writes the record and `save_log()` writes the log line.
3. The task squares its input and is marked as completed. Task 5 is marked as failed instead, with result 0 and exit value 1.
4. The final status is saved to all three files. `save_result()` writes the result.
5. After the last task, the number of completed and failed tasks is added to each file.
6. The files are closed with `fclose()`.

The exit value is a number the program chooses for each task. No child processes are created here.

### Error handling

- If any file cannot be opened, the program prints the error, closes the files that did open and stops.
- Every write is checked. If one fails, the program stops saving tasks.
- `fclose()` is checked too, because some write errors only appear when a file is closed.

### How to run

Run it from the project root. The paths start with `data/`, so the files cannot be opened from another folder.

```bash
make bin/phase3/task_04_file_storage
./bin/phase3/task_04_file_storage
```

### Example output

The terminal shows one line for each task, then the totals:

```text
[Stored] Task 4 | COMPLETED
[Stored] Task 5 | FAILED
...
Completed: 9 | Failed: 1
Storage completed successfully.
```

These lines are from `data/phase3_task_results.txt`:

```text
Task 4 | Result: 1600 | Exit: 0 | Status: COMPLETED
Task 5 | Result: 0 | Exit: 1 | Status: FAILED
```

The program returns `EXIT_SUCCESS` only when every write succeeds and all 10 tasks are stored. The planned failure of task 5 does not count as an error.
