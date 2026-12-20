"use strict";

/*
 * Final_Integration/mini_os.c: two workers with three threads each. Workers
 * restart the program with execvp(), and threads wait on a semaphore.
 */

const FINAL_THREADS = 3;

const finalDemo = createQueueDemo({
  threads: FINAL_THREADS,
  // The parent is already running while new workers start up, so it gets a head start.
  submitWeight: 8,
  state: () => ({ semTasks: 0 }),

  opening: {
    say: "Ten numbers are waiting to be squared. Run the program, or step through it one event at a time.",
    call: "./bin/final/mini_os",
    log: ["=== AlanaOS Mini OS Task Manager ==="],
  },

  ready: (s, p) => ({
    say: `Worker ${p + 1} restarts the program in worker mode. Its PID stays the same.`,
    call: "execvp(program_path, worker_arguments)",
    log: [
      `[Child ${p + 1}] PID ${s.workers[p].pid}, PPID ${s.pid}; execvp() worker mode.`,
      `[Worker process ${p + 1}] PID ${s.workers[p].pid}, PPID ${s.pid}; PID preserved across execvp().`,
    ],
  }),

  onSubmit(s, id) {
    s.semTasks++;
    return {
      say: `The parent locks the queue, adds task ${id}, and signals that work is ready.`,
      call: "sem_post(available_tasks)",
    };
  },

  onTake: (s) => { s.semTasks--; },

  shutdown(s) {
    s.semTasks += PROCESSES * FINAL_THREADS;
    return {
      say: "All tasks are submitted. The parent sends six more signals so every thread can wake up and leave.",
      call: "shared->shutdown = 1",
    };
  },

  idle(s, p, t, { takeTask, exitThread }) {
    if (s.semTasks === 0) return null;
    if (s.queue.length) return { weight: 1, run: () => takeTask(s, p, t) };
    if (!s.shutdown) return null;
    return {
      weight: 1,
      run() {
        s.semTasks--;
        return exitThread(s, p, t);
      },
    };
  },

  idleText: () => "waiting",

  log: {
    fork: (s, p) => `[Main] Worker process ${p + 1} started: PID ${s.workers[p].pid}, PPID ${s.pid}.`,
    thread: (s, p, thread) => `[Worker thread ${thread.id} | PID ${s.workers[p].pid}]`,
    submit: (id) => `[Main] Submitted task ${id} (square task ${id}).`,
    result: (s, p, id) =>
      `[Result] Task ${id} | Worker PID ${s.workers[p].pid} | Thread ${s.doneBy[id]} | Result ${squareFor(id)} | COMPLETED`,
    summary: (s) => [
      "",
      "=== Final Integration Summary ===",
      `Tasks submitted: ${s.submitted}`,
      `Tasks completed: ${s.completed}`,
      `Results received through pipes: ${s.results}`,
      "Duplicate results: 0 | Missing task IDs: 0",
      ...s.workers.map((worker, p) =>
        `Worker ${p + 1}: PID ${worker.pid} | PPID ${s.pid} | Status COMPLETED | Exit code 0 | Signal 0 | Collected YES`),
      "Worker threads created: 6/6 | joined: 6/6",
      "Queue empty: YES",
      "Overall system status: PASSED",
    ],
  },

  done: {
    say: "Passed. Ten tasks submitted, ten results checked, none missing and none duplicated.",
    call: "shm_unlink(shared_name)",
  },

  renderSync: (s) => { $("sem-tasks").textContent = s.semTasks; },
});

const player = createPlayer(finalDemo);
