# Phase 3 – Task 02: Memory Allocation Tracking

<!-- Document task_02_memory_allocation.c here. -->
1. Overview
The Memory Allocation Tracking Component is responsible for monitoring the dynamic memory allocated and released during task execution in AlanaOS.

Each task is allocated a separate memory block using malloc(). The system stores the address of each allocated task and maintains statistics about memory consumption. Once a task completes its execution, the allocated memory is released using free().

The component provides a final memory usage report to verify that all tracked memory allocations have been successfully released.
2. Objectives
The main objectives of this component are to:
- Implement dynamic memory allocation using malloc().
- Release allocated memory using free().
- Track memory consumption during task execution.
- Monitor the total allocated and freed memory.
- Calculate the current and peak memory usage.
- Prevent duplicate allocations for the same task ID.
- Prevent double-free operations.
- Detect remaining tracked memory allocations.
- Generate a final memory usage report.
3. Operating System Concepts
3.1 Dynamic Memory Allocation
Dynamic memory allocation allows a program to request memory during runtime according to its requirements.

In this component, memory is dynamically allocated for each task using the malloc() function.
Task *copy = malloc(sizeof(Task));
The sizeof() operator determines the required memory size for a single task, while malloc() allocates the requested memory and returns a pointer to the allocated block.
3.2 Memory Deallocation
Memory deallocation is the process of releasing previously allocated memory after it is no longer required.
free(memory->tasks[id - 1]);
This allows the allocated memory to become available for future allocations.
3.3 Heap Memory
Heap memory is used for dynamic memory allocation during program execution. Each dynamically allocated task remains available until its memory is explicitly released.

The memory tracker stores pointers to these allocated memory blocks to manage their lifetime.
3.4 Memory Leak Prevention
A memory leak occurs when dynamically allocated memory is no longer needed but remains allocated.

The component helps prevent memory leaks by releasing each allocated task after execution and comparing the total allocated memory with the total freed memory.
3.5 Dangling Pointer Prevention
A dangling pointer is a pointer that refers to memory that has already been released.

To avoid retaining invalid memory addresses, the system assigns NULL to each stored pointer immediately after releasing its memory.
memory->tasks[id - 1] = NULL;
4. Libraries Used
Library	Purpose
<stdio.h>	Provides input and output functions for displaying results, reports, and error messages.
<stdlib.h>	Provides dynamic memory management functions, including malloc() and free(), and program exit codes.
5. Data Structures
The component uses two main structures and an enumeration to organize task information and memory statistics.
5.1 Task Status
typedef enum {
    TASK_PENDING,
    TASK_RUNNING,
    TASK_COMPLETED,
    TASK_FAILED
} TaskStatus;
The TaskStatus enumeration represents the possible execution states of a task.
Status	Description
TASK_PENDING	The task is waiting for execution.
TASK_RUNNING	The task is currently being executed.
TASK_COMPLETED	The task has completed successfully.
TASK_FAILED	The task has encountered an execution failure.
The enumeration maintains compatibility with the task representation used in the AlanaOS project.
5.2 Task Structure
typedef struct {
    int task_id;
    int data;
    TaskStatus status;
    char name[TASK_NAME_LENGTH];
} Task;
The Task structure stores the information required to represent an individual task.
Variable	Data Type	Description
task_id	int	Unique identifier assigned to the task.
data	int	Input value used during task execution.
status	TaskStatus	Current execution state of the task.
name	char[32]	Descriptive name of the task.
5.3 MemoryTracker Structure
typedef struct {
    Task *tasks[TASK_COUNT];
    size_t allocated;
    size_t freed;
    size_t peak;
} MemoryTracker;
The MemoryTracker structure is responsible for maintaining memory addresses and memory usage statistics throughout program execution.
Variable	Data Type	Description
tasks	Array of Task pointers	Stores the addresses of dynamically allocated tasks.
allocated	size_t	Total number of bytes successfully allocated.
freed	size_t	Total number of bytes released.
peak	size_t	Maximum amount of tracked memory allocated at any point during execution.
The size_t data type is used because it is designed to represent memory sizes and is the return type of the sizeof() operator.
6. Implementation
6.1 Memory Tracker Initialization
At the beginning of program execution, the memory tracker is initialized.
MemoryTracker memory = {0};
int submitted = 0;
The initialization ensures that:
- All task pointers are initialized to NULL.
- Total allocated memory starts at zero.
- Total freed memory starts at zero.
- Peak memory usage starts at zero.
- The submitted task counter starts at zero.
This provides a valid initial state before any memory allocation occurs.
6.2 Task Creation
The program creates ten tasks using the same task data pattern used in the existing AlanaOS implementation.
Task task = {
    .task_id = id,
    .data = 1000000 + id,
    .status = TASK_PENDING
};
Each task receives a unique identifier, an input value, and an initial pending status.

A descriptive name is assigned using snprintf().
snprintf(task.name, sizeof(task.name),
         "square task %d", id);
Using snprintf() limits the number of characters written into the task name buffer and helps prevent buffer overflow.
6.3 Memory Allocation and Tracking
The track_task() function is responsible for allocating memory and registering each task in the memory tracker.
static int track_task(MemoryTracker *memory,
                      const Task *task)
Parameters
- memory is a pointer to the memory tracker.
- task is a pointer to the original task information.
Return values
- 1 indicates successful allocation and registration.
- 0 indicates an invalid task ID, duplicate allocation, or allocation failure.
Step 1 – Validate the Task ID
int id = task->task_id;

if (id < 1 || id > TASK_COUNT ||
    memory->tasks[id - 1] != NULL) {
    return 0;
}
The function checks whether the task ID is within the valid range and whether memory has already been allocated for that task.

The expression id - 1 converts task identifiers, which start at 1, into array indexes, which start at 0.
Step 2 – Allocate Memory
Task *copy = malloc(sizeof(Task));

if (copy == NULL) {
    perror("malloc");
    return 0;
}
The system requests enough heap memory to store one complete Task structure.

If memory allocation fails, the function displays an error message and returns a failure value.
Step 3 – Copy and Store Task Information
*copy = *task;
memory->tasks[id - 1] = copy;
The original task information is copied into the dynamically allocated memory block.

The address of the allocated block is then stored in the corresponding position of the memory tracker array.
Step 4 – Update Memory Statistics
memory->allocated += sizeof(Task);

size_t current = memory->allocated - memory->freed;
The total allocated memory increases by the size of one task.

Current memory usage is calculated using the following formula.
Current Memory Usage = Total Allocated Memory
                       - Total Freed Memory
Step 5 – Update Peak Memory Usage
if (current > memory->peak) {
    memory->peak = current;
}
The current memory usage is compared with the previously recorded peak value.

If the current usage exceeds the previous maximum, the peak value is updated.

This allows the system to record the highest amount of tracked memory used during execution.
6.4 Task Execution
After the allocation phase, the program executes the successfully registered tasks.
for (int id = 1; id <= submitted; ++id) {
    Task *task = memory.tasks[id - 1];

    task->status = TASK_RUNNING;

    long long result =
        (long long)task->data * task->data;

    task->status = TASK_COMPLETED;

    printf("[Result]   %s = %lld\n",
           task->name, result);

    release_task(&memory, id);
}
Each task performs a square calculation using its input value.

The task execution follows these steps:
1. Retrieve the dynamically allocated task.
2. Change its status to TASK_RUNNING.
3. Calculate the square of its input value.
4. Change its status to TASK_COMPLETED.
5. Display the execution result.
6. Release the allocated memory.
The long long data type is used to store large calculation results. Type casting is performed before multiplication to prevent integer overflow for the task inputs used in the project.
6.5 Memory Deallocation
The release_task() function is responsible for releasing memory after task execution.
static int release_task(MemoryTracker *memory, int id)
Parameters
- memory is a pointer to the memory tracker.
- id is the identifier of the task whose memory should be released.
Return values
- 1 indicates successful memory deallocation.
- 0 indicates an invalid task ID or an empty memory slot.
Step 1 – Validate the Memory Address
if (id < 1 || id > TASK_COUNT ||
    memory->tasks[id - 1] == NULL) {
    return 0;
}
The function verifies that the task ID is valid and that the corresponding memory block is currently allocated.
Step 2 – Release Allocated Memory
free(memory->tasks[id - 1]);
The free() function releases the dynamically allocated memory associated with the selected task.
Step 3 – Reset the Pointer
memory->tasks[id - 1] = NULL;
The pointer is reset to prevent accidental access to released memory and repeated deallocation through the same tracker entry.
Step 4 – Update Released Memory Statistics
memory->freed += sizeof(Task);
The total freed memory is increased by the size of the released task.

The system then displays the remaining memory usage.
7. Memory Tracking Workflow
          Start Program
                |
                v
    Initialize Memory Tracker
                |
                v
           Create Task
                |
                v
        Validate Task ID
                |
                v
    Allocate Memory - malloc()
                |
                v
      Store Task Pointer
                |
                v
    Update Memory Statistics
                |
                v
       Update Peak Usage
                |
                v
    Repeat for Remaining Tasks
                |
                v
          Execute Task
                |
                v
      Release Memory - free()
                |
                v
       Reset Pointer to NULL
                |
                v
      Update Released Memory
                |
                v
    Repeat for Allocated Tasks
                |
                v
     Generate Memory Report
                |
                v
           End Program
8. Memory Usage Calculations
During testing, the size of one Task structure was 44 bytes.
Structure Member	Memory Size
task_id	4 bytes
data	4 bytes
status	4 bytes
name[32]	32 bytes
Total	44 bytes
The exact structure size may vary depending on the compiler, architecture, and memory alignment requirements. Therefore, the implementation uses sizeof(Task) to determine the required allocation size automatically.
Total Allocated Memory
Total Allocated Memory = Number of Tasks × Size of Task

Total Allocated Memory = 10 × 44

Total Allocated Memory = 440 bytes
Current Memory Usage
Current Memory Usage = Allocated Memory - Freed Memory
Peak Memory Usage
Peak Memory Usage = Maximum Current Memory Usage
Since all ten tasks are allocated before the execution and deallocation stage, peak memory usage reaches 440 bytes in the tested environment.
Remaining Memory
Remaining Memory = 440 - 440

Remaining Memory = 0 bytes
9. Memory Usage During Execution
The following table demonstrates how memory consumption changes during task allocation and deallocation.
Operation	Allocated (Bytes)	Freed (Bytes)	Current (Bytes)	Peak (Bytes)
Initialization	0	0	0	0
Allocate Task 1	44	0	44	44
Allocate Task 2	88	0	88	88
Allocate Task 3	132	0	132	132
Allocate Task 4	176	0	176	176
Allocate Task 5	220	0	220	220
Allocate Task 6	264	0	264	264
Allocate Task 7	308	0	308	308
Allocate Task 8	352	0	352	352
Allocate Task 9	396	0	396	396
Allocate Task 10	440	0	440	440
Release Task 1	440	44	396	440
Release Task 2	440	88	352	440
Release Task 3	440	132	308	440
Release Task 4	440	176	264	440
Release Task 5	440	220	220	440
Release Task 6	440	264	176	440
Release Task 7	440	308	132	440
Release Task 8	440	352	88	440
Release Task 9	440	396	44	440
Release Task 10	440	440	0	440
10. Error Handling and Memory Safety
The memory tracker includes several validation and error-handling mechanisms.
Potential Problem	Implemented Solution
Invalid task ID	Validate the task ID before accessing the array.
Memory allocation failure	Check whether malloc() returns NULL.
Duplicate allocation	Verify that the corresponding memory slot is empty.
Double free	Check whether the stored pointer is NULL before deallocation.
Dangling pointer	Assign NULL immediately after releasing memory.
Memory leak	Release every successfully allocated task and check remaining memory.
Integer overflow	Convert the input to long long before multiplication.
Buffer overflow	Use snprintf() with the available buffer size.
Partial allocation failure	Stop creating new tasks and release previously allocated tasks.
11. Compilation and Execution
The component can be compiled and executed independently on Linux using GCC.
Compilation
gcc -std=c11 -Wall -Wextra -Wpedantic memory_tracker.c -o memory_tracker
Execution
./memory_tracker
The program automatically creates ten tasks, tracks their memory allocations, executes their calculations, releases their memory, and displays the final memory report.
12. Expected Output
=== AlanaOS Task Memory Tracker ===

[Allocate] Task  1 | In use: 44 bytes
[Allocate] Task  2 | In use: 88 bytes
[Allocate] Task  3 | In use: 132 bytes
[Allocate] Task  4 | In use: 176 bytes
[Allocate] Task  5 | In use: 220 bytes
[Allocate] Task  6 | In use: 264 bytes
[Allocate] Task  7 | In use: 308 bytes
[Allocate] Task  8 | In use: 352 bytes
[Allocate] Task  9 | In use: 396 bytes
[Allocate] Task 10 | In use: 440 bytes

[Result]   square task 1 = 1000002000001
[Free]     Task  1 | In use: 396 bytes

[Result]   square task 2 = 1000004000004
[Free]     Task  2 | In use: 352 bytes

[Result]   square task 3 = 1000006000009
[Free]     Task  3 | In use: 308 bytes

[Result]   square task 4 = 1000008000016
[Free]     Task  4 | In use: 264 bytes

[Result]   square task 5 = 1000010000025
[Free]     Task  5 | In use: 220 bytes

[Result]   square task 6 = 1000012000036
[Free]     Task  6 | In use: 176 bytes

[Result]   square task 7 = 1000014000049
[Free]     Task  7 | In use: 132 bytes

[Result]   square task 8 = 1000016000064
[Free]     Task  8 | In use: 88 bytes

[Result]   square task 9 = 1000018000081
[Free]     Task  9 | In use: 44 bytes

[Result]   square task 10 = 1000020000100
[Free]     Task 10 | In use: 0 bytes

=== Task Memory Summary ===

Tasks tracked:   10/10
Total allocated: 440 bytes
Total freed:     440 bytes
Peak usage:      440 bytes
Still allocated: 0 bytes
13. Testing and Validation
The component was tested using GCC on Windows with MinGW to verify allocation, deallocation, memory statistics, and error handling.
Test Case	Expected Result	Status
Allocate ten tasks	All tasks are successfully allocated.	Passed
Execute task calculations	All square calculations produce correct results.	Passed
Release allocated memory	Remaining tracked memory reaches zero.	Passed
Duplicate task allocation	Duplicate allocation is rejected.	Passed
Invalid task ID	Invalid identifiers are rejected.	Passed
Double-free attempt	Repeated release is rejected.	Passed
Memory slot reuse	A released slot can be allocated again.	Passed
Peak memory tracking	Maximum memory usage is recorded correctly.	Passed
Simulated allocation failure	Previously allocated memory is released successfully.	Passed
14. Time and Space Complexity
Operation	Time Complexity
Task allocation and registration	O(1)*
Task lookup by ID	O(1)
Memory statistics update	O(1)
Peak memory update	O(1)
Task release and statistics update	O(1)*
Processing all tasks	O(n)*
*The complexity describes the tracking operations for fixed-size tasks, excluding the internal implementation costs of malloc() and free().

The space complexity is O(n) because the component stores pointers and dynamically allocated task structures proportional to the number of tasks.
15. Integration with AlanaOS
The memory tracking component follows the existing task structure and task identifier system used in AlanaOS.

During full project integration, the component can be connected to the task management workflow through the following steps:
1. The main process creates a new task.
2. The memory tracker allocates and registers the task.
3. The task information is submitted to the shared task queue.
4. A worker retrieves and executes the task.
5. The main process receives the execution result.
6. The memory tracker releases the corresponding allocation using the task ID.
7. Memory statistics are included in the final system report.
The current component runs independently and performs sequential memory tracking. During concurrent integration, shared tracker updates should be protected using appropriate synchronization mechanisms when multiple threads access the same tracker.

The reported memory statistics cover the dynamically allocated task structures managed by this component.
16. Conclusion
The Memory Allocation Tracking Component demonstrates the practical application of dynamic memory management in AlanaOS.

The implementation uses malloc() to allocate memory, pointers to maintain task addresses, and free() to release memory after task execution. It also records memory usage statistics and provides validation mechanisms to prevent common memory management errors.

During testing, all ten tasks were successfully allocated and executed, with a total tracked allocation of 440 bytes and zero remaining allocated bytes after completion.

The component satisfies the Phase 3 requirement of implementing a memory allocation tracking mechanism and provides a foundation for integration with the existing AlanaOS task management system.
