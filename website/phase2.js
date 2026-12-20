"use strict";

/*
 * Phase_2/phase2_integrated.c: two workers with two threads each. There is no
 * execvp(), and idle threads sleep on a condition variable.
 */

const PHASE2_THREADS = 2;

const sleepers = (s) => s.workers.flatMap((worker) => worker.threads).filter((thread) => thread.asleep);

function wake(thread) {
  thread.asleep = false;
  thread.woken = true;
}

const phase2Demo = createQueueDemo({
  threads: PHASE2_THREADS,
  // Low enough that threads sometimes get there first and have to sleep.
  submitWeight: 2.5,
  state: () => ({}),

  opening: {
    say: "Ten numbers are waiting to be squared by four threads. Run the program, or step through it one event at a time.",
    call: "./bin/phase2/phase2_integrated",
    log: ["=== AlanaOS Phase 2 Integration ==="],
  },

  onSubmit(s, id) {
    const asleep = sleepers(s);
    const sleeper = asleep[Math.floor(Math.random() * asleep.length)];
    if (sleeper) wake(sleeper);
    return {
      say: `The parent locks the queue and adds task ${id}. ` +
        (sleeper ? `Its signal wakes thread ${sleeper.id}.` : "It signals too, but no thread is asleep."),
      call: "pthread_cond_signal(&queue_condition)",
    };
  },

  onTake: (s, thread) => { thread.woken = false; },

  shutdown(s) {
    const asleep = sleepers(s);
    asleep.forEach(wake);
    return {
      say: "All tasks are submitted. The parent sets the shutdown flag and " +
        (asleep.length ? "wakes every sleeping thread." : "signals everyone, though no thread is asleep."),
      call: "pthread_cond_broadcast(&queue_condition)",
    };
  },

  idle(s, p, t, { takeTask, exitThread }) {
    const thread = s.workers[p].threads[t];
    if (thread.asleep) return null;
    if (s.queue.length) return { weight: 1, run: () => takeTask(s, p, t) };
    if (s.shutdown) return { weight: 1, run: () => exitThread(s, p, t) };
    return {
      weight: 1,
      run() {
        const late = thread.woken;
        thread.asleep = true;
        thread.woken = false;
        return {
          say: late
            ? `Thread ${thread.id} wakes, but another thread already took the task, so it goes back to sleep.`
            : `Thread ${thread.id} finds the queue empty. It lets go of the mutex and sleeps until it is signalled.`,
          call: "pthread_cond_wait(&queue_condition, &mutex)",
        };
      },
    };
  },

  idleText: (thread) => (thread.asleep ? "asleep" : "awake"),

  log: {
    fork: (s, p) => `[Main] Started worker process ${p + 1}, PID ${s.workers[p].pid}.`,
    thread: (s, p, thread) => `[Worker ${thread.id} | PID ${s.workers[p].pid}]`,
    submit: (id) => `[Main] Enqueued task ${id} (square task ${id}).`,
    completed: (s, p, thread, id) =>
      `[Worker ${thread.id} | PID ${s.workers[p].pid}] Task ${id}: ${squareFor(id)} (COMPLETED).`,
    result: (s, p, id) =>
      `[Result] Task ${id} | PID ${s.workers[p].pid} | Thread ${s.doneBy[id]} | Result ${squareFor(id)} | COMPLETED`,
    summary: (s) => [
      "",
      "=== Final Summary ===",
      `Tasks completed: ${s.completed}/10; results received: ${s.results}/10.`,
      "Worker threads created/joined: 4/4; child processes successful: 2/2.",
      "Overall status: SUCCESS.",
    ],
  },

  done: {
    say: "Success. Ten tasks completed, ten results received, and both workers exited cleanly.",
    call: "shm_unlink(shared_memory_name)",
  },

  renderSync: (s) => { $("sleeping").textContent = sleepers(s).length; },
});

const player = createPlayer(phase2Demo);
