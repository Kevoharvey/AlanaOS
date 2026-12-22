CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -Wpedantic
LDLIBS  := -pthread
ifeq ($(shell uname -s),Linux)
LDLIBS  += -lrt
endif

BIN := bin

PHASE1 := $(BIN)/phase1/task_01_process_creation \
          $(BIN)/phase1/task_02_process_execution \
          $(BIN)/phase1/task_03_process_synchronization \
          $(BIN)/phase1/task_04_process_tracking \
          $(BIN)/phase1/phase1_integrated

PHASE2 := $(BIN)/phase2/task_01_shared_task_queue \
          $(BIN)/phase2/task_02_ipc_communication \
          $(BIN)/phase2/task_03_worker_threads \
          $(BIN)/phase2/task_04_mutex_semaphore \
          $(BIN)/phase2/task_05_worker_synchronization \
          $(BIN)/phase2/phase2_integrated

# Phase 3 files are empty templates. Add phase3 to `all` and $(PHASE3) to `test` once they are written.
PHASE3 := $(BIN)/phase3/task_01_task_scheduling \
          $(BIN)/phase3/task_02_memory_allocation \
          $(BIN)/phase3/task_03_page_replacement \
          $(BIN)/phase3/task_04_file_storage

FINAL := $(BIN)/final/mini_os

DEMOS := $(BIN)/demos/alanaos \
         $(BIN)/demos/child_process_tasks \
         $(BIN)/demos/task_monitoring \
         $(BIN)/demos/sync_workers \
         $(BIN)/demos/worker_threads

.PHONY: all phase1 phase2 phase3 final demos test clean

all: phase1 phase2 final demos

phase1: $(PHASE1)
phase2: $(PHASE2)
phase3: $(PHASE3)
final: $(FINAL)
demos: $(DEMOS)

$(BIN)/phase1/%: Phase_1/Tasks/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

$(BIN)/phase1/phase1_integrated: Phase_1/phase1_integrated.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

$(BIN)/phase2/%: Phase_2/Tasks/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

$(BIN)/phase2/phase2_integrated: Phase_2/phase2_integrated.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

$(BIN)/phase3/%: Phase_3/Tasks/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

$(BIN)/final/mini_os: Final_Integration/mini_os.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

$(BIN)/demos/alanaos: src/batch_monitor/main.c src/batch_monitor/process_execution.c include/process_execution.h
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -Iinclude src/batch_monitor/main.c src/batch_monitor/process_execution.c -o $@ $(LDLIBS)

$(BIN)/demos/child_process_tasks: src/interactive_demo/child_process_tasks.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

$(BIN)/demos/task_monitoring: src/task_monitoring/task_monitoring.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

$(BIN)/demos/sync_workers: src/synchronization/sync_workers.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

$(BIN)/demos/worker_threads: src/worker_threads.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

test: phase1 phase2 final
	@failed=0; \
	for program in $(PHASE1) $(PHASE2) $(FINAL); do \
		if ./$$program > /dev/null 2>&1; then \
			printf '  PASS  %s\n' $$program; \
		else \
			printf '  FAIL  %s\n' $$program; failed=1; \
		fi; \
	done; \
	exit $$failed

clean:
	rm -rf $(BIN)
