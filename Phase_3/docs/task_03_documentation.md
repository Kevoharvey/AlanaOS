# Phase 3 – Task 03: Page Replacement Simulator

When a program needs a page that is not in memory, the operating system has to load it. This is a page fault. If memory is full, a page already in memory must be replaced first.

The program in `task_03_page_replacement.c` simulates two ways of choosing that page, using the same 13 page requests and 3 memory frames:

| Algorithm | Page it replaces |
| --- | --- |
| **FIFO** (first in, first out) | The page that was loaded first |
| **LRU** (least recently used) | The page that has gone unused the longest |

### Data structures

- `Algorithm` selects `FIFO` or `LRU`.
- `Frame` stores the page it holds and a `time`. A frame that holds no page is marked `EMPTY`.

### How it works

1. `main()` defines the page requests and calls `simulate()` once for each algorithm.
2. `simulate()` starts with every frame empty and handles the requests in order. The position of a request is used as its time.
3. `find_page()` checks whether the page is already in a frame. If it is, the request is a hit.
4. If it is not, the request is a page fault. `choose_frame()` returns an empty frame if there is one, otherwise the frame with the oldest time. The new page is loaded there.
5. After each request, the program prints the frames and whether it was a hit or a fault.
6. `main()` prints the total faults and hits for each algorithm.

The only difference between the algorithms is when `time` changes. Both set it when a page is loaded, but LRU also updates it on every hit. The oldest time therefore means "loaded first" in FIFO and "used least recently" in LRU.

### How to run

From the project root:

```bash
make bin/phase3/task_03_page_replacement
./bin/phase3/task_03_page_replacement
```

### Example output

The program prints one line for each request. These lines from the FIFO run show a fault that replaces a page, followed by a hit:

```text
Page 2 | [ 2 ][ 0 ][ 1 ] | FAULT, replaced page 7
Page 0 | [ 2 ][ 0 ][ 1 ] | HIT
```

The final summary is the same on every run:

```text
=== Page Replacement Summary ===
FIFO: 10 faults, 3 hits
LRU:  9 faults, 4 hits
```

LRU has one fewer fault here. The first difference comes when page 3 is requested. FIFO replaces page 0 because it was loaded before page 1, although it was used a moment ago. Page 0 is requested next, which causes another fault. LRU keeps page 0 and replaces page 1, so that request is a hit.

The program returns `EXIT_SUCCESS` only when both fault counts match the known correct values, 10 and 9. If you change the page requests or the number of frames, update `expected_fifo` and `expected_lru` in `main()` as well.
