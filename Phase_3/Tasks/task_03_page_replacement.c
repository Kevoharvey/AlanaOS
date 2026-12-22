/* Task 03: Implement a memory allocation tracking component or a Page Replacement simulator. */
#include <stdio.h>
#include <stdlib.h>

enum { FRAME_COUNT = 3, EMPTY = -1 };

typedef enum {
    FIFO, /* Replace the page that was loaded first. */
    LRU   /* Replace the page that was used least recently. */
} Algorithm;

typedef struct {
    int page;
    int time; /* FIFO: when it was loaded. LRU: when it was last used. */
} Frame;

/* Returns the index of the frame holding this page, or -1 if it is not loaded. */
static int find_page(const Frame frames[], int page)
{
    for (int i = 0; i < FRAME_COUNT; ++i) {
        if (frames[i].page == page) {
            return i;
        }
    }
    return -1;
}

/* Returns an empty frame if there is one, otherwise the frame with the oldest time. */
static int choose_frame(const Frame frames[])
{
    int oldest = 0;
    for (int i = 0; i < FRAME_COUNT; ++i) {
        if (frames[i].page == EMPTY) {
            return i;
        }
        if (frames[i].time < frames[oldest].time) {
            oldest = i;
        }
    }
    return oldest;
}

static void print_frames(const Frame frames[])
{
    for (int i = 0; i < FRAME_COUNT; ++i) {
        if (frames[i].page == EMPTY) {
            printf("[ - ]");
        } else {
            printf("[%2d ]", frames[i].page);
        }
    }
}

/* Goes through every page request and returns the number of page faults. */
static int simulate(Algorithm algorithm, const int pages[], int count)
{
    Frame frames[FRAME_COUNT];
    int faults = 0;

    for (int i = 0; i < FRAME_COUNT; ++i) {
        frames[i] = (Frame){EMPTY, 0};
    }

    printf("\n--- %s ---\n", algorithm == FIFO ? "FIFO" : "LRU");
    for (int time = 0; time < count; ++time) {
        int index = find_page(frames, pages[time]);
        int replaced = EMPTY;
        int fault = index == -1;

        if (fault) {
            ++faults;
            index = choose_frame(frames);
            replaced = frames[index].page;
            frames[index] = (Frame){pages[time], time};
        } else if (algorithm == LRU) {
            frames[index].time = time;
        }

        printf("Page %d | ", pages[time]);
        print_frames(frames);
        printf(" | %s", fault ? "FAULT" : "HIT");
        if (replaced != EMPTY) {
            printf(", replaced page %d", replaced);
        }
        putchar('\n');
    }
    return faults;
}

int main(void)
{
    const int pages[] = {7, 0, 1, 2, 0, 3, 0, 4, 2, 3, 0, 3, 2};
    const int count = (int)(sizeof(pages) / sizeof(pages[0]));
    /* Known correct fault counts for these pages and three frames. */
    const int expected_fifo = 10;
    const int expected_lru = 9;

    puts("=== AlanaOS Page Replacement Simulator ===");
    printf("Page requests: %d | Frames: %d\n", count, FRAME_COUNT);

    int fifo_faults = simulate(FIFO, pages, count);
    int lru_faults = simulate(LRU, pages, count);

    puts("\n=== Page Replacement Summary ===");
    printf("FIFO: %d faults, %d hits\n", fifo_faults, count - fifo_faults);
    printf("LRU:  %d faults, %d hits\n", lru_faults, count - lru_faults);

    return fifo_faults == expected_fifo && lru_faults == expected_lru
               ? EXIT_SUCCESS : EXIT_FAILURE;
}
