"use strict";

/*
 * The queue board used by the final program and Phase 2. Both have one parent,
 * two worker processes, a ten-slot circular queue and one result pipe per
 * worker. What differs (how threads wait, log wording) comes from `rules`:
 *
 *   threads              threads per worker process
 *   opening              the first event
 *   ready(s, p)          optional extra step before a worker starts threads
 *   onSubmit/onTake(s)   bookkeeping; onSubmit may return {say, call}
 *   shutdown(s)          the event after the last task is submitted
 *   idle(s, p, t)        what an idle thread can do: {weight, run} or null
 *   idleText(thread)     label for an idle thread
 *   log                  functions that format output lines
 *   done                 the closing {say, call}
 *   renderSync(s)        update the numbers under the ring
 */

const TASKS = 10;
const CAPACITY = 10;
const PROCESSES = 2;

const dataFor = (id) => 1000000 + id;
const squareFor = (id) => BigInt(dataFor(id)) ** 2n;
const allExited = (worker) => worker.threads.every((thread) => thread.state === "exited");

function createQueueDemo(rules) {
  const ui = { tray: [], ring: [], workers: [], stones: [] };
  let sim;

  function build() {
    for (let id = 1; id <= TASKS; id++) {
      const row = make("li");
      const pit = make("div", "pit");
      const value = make("span", "value");
      row.append(pit, value);
      $("tray").append(row);
      ui.tray.push({ row, pit, value });
      ui.stones.push(makeStone(id));
    }

    for (let i = 0; i < CAPACITY; i++) {
      const pit = make("div", "pit");
      placeOnRing(pit, i, 37);
      $("ring").append(pit);
      ui.ring.push(pit);
    }

    for (let p = 0; p < PROCESSES; p++) {
      const root = make("section", "worker " + (p ? "two" : "one"));
      const title = make("h2", "", "Worker " + (p + 1));
      title.id = "worker-title-" + p;
      root.setAttribute("aria-labelledby", title.id);
      const meta = make("p", "meta");
      const threadRow = make("div", "threads");
      const threads = [];
      for (let t = 0; t < rules.threads; t++) {
        const cell = make("div", "thread");
        const pit = make("div", "pit");
        const name = make("span");
        const state = make("span", "state");
        cell.append(pit, name, state);
        threadRow.append(cell);
        threads.push({ cell, pit, name, state });
      }
      const pipeWrap = make("div", "pipe-wrap");
      const pipe = make("div", "pipe");
      const pipeSlots = Array.from({ length: TASKS }, () => make("i"));
      pipe.append(...pipeSlots);
      pipeWrap.append(make("span", "", "Result pipe"), pipe);
      root.append(title, meta, threadRow, pipeWrap);
      $("workers").append(root);
      ui.workers.push({ root, meta, threads, pipe, pipeSlots });
    }
  }

  function placeOnRing(node, index, radius) {
    const angle = (index / CAPACITY) * 2 * Math.PI - Math.PI / 2;
    node.style.left = 50 + radius * Math.cos(angle) + "%";
    node.style.top = 50 + radius * Math.sin(angle) + "%";
  }

  function newSim() {
    const pid = randomPid();
    return {
      pid,
      submitted: 0,
      shutdown: false,
      reading: 0,
      waited: 0,
      finished: false,
      front: 0,
      rear: 0,
      queue: [],            // task ids, oldest first
      nextThread: 0,
      completed: 0,
      results: 0,
      mutex: null,
      // place[id] is where that task's stone is: {at, p, t, slot}
      place: Array.from({ length: TASKS + 1 }, () => ({ at: "tray" })),
      owner: Array(TASKS + 1).fill(null),    // worker index that took the task
      doneBy: Array(TASKS + 1).fill(0),      // thread id that took the task
      returned: Array(TASKS + 1).fill(false),
      workers: Array.from({ length: PROCESSES }, (_, p) => ({
        pid: pid + 1 + p,
        forked: false,
        ready: !rules.ready,
        collected: false,
        pipe: [],
        threads: Array.from({ length: rules.threads }, () => ({ id: 0, state: "none", task: 0, work: 0 })),
      })),
      ...rules.state(),
    };
  }

  /* Every action that could legally happen next, with a scheduling weight. */
  function enabledActions(s) {
    const actions = [];
    const add = (weight, run) => actions.push({ weight, run });

    const unforked = s.workers.findIndex((worker) => !worker.forked);
    if (unforked !== -1) {
      add(5, () => fork(s, unforked));
    } else if (s.submitted < TASKS) {
      if (s.queue.length < CAPACITY) add(rules.submitWeight, () => submit(s));
    } else if (!s.shutdown) {
      add(3, () => {
        s.shutdown = true;
        s.mutex = "Parent";
        return rules.shutdown(s);
      });
    } else if (s.reading < PROCESSES) {
      // The parent drains pipe 1 until it closes, and only then reads pipe 2.
      const worker = s.workers[s.reading];
      if (worker.pipe.length) add(2, () => readResult(s, s.reading));
      else if (allExited(worker)) add(4, () => endOfPipe(s, s.reading));
    } else if (s.waited < PROCESSES) {
      add(1, () => collect(s, s.waited));
    } else {
      add(1, () => finish(s));
    }

    s.workers.forEach((worker, p) => {
      if (!worker.forked) return;
      if (!worker.ready) {
        add(1.5, () => {
          worker.ready = true;
          return rules.ready(s, p);
        });
        return;
      }
      worker.threads.forEach((thread, t) => {
        if (thread.state === "none") add(1, () => startThread(s, p, t));
        else if (thread.state === "busy" && thread.work <= 0) add(2, () => finishTask(s, p, t));
        else if (thread.state === "idle") {
          const action = rules.idle(s, p, t, { takeTask, exitThread });
          if (action) actions.push(action);
        }
      });
    });
    return actions;
  }

  function fork(s, p) {
    const worker = s.workers[p];
    worker.forked = true;
    return {
      say: `The parent copies itself to create worker ${p + 1}.`,
      call: "fork()",
      log: [rules.log.fork(s, p)],
    };
  }

  function startThread(s, p, t) {
    const thread = s.workers[p].threads[t];
    thread.id = ++s.nextThread;
    thread.state = "idle";
    s.mutex = "Thread " + thread.id;
    return {
      say: `Worker ${p + 1} starts thread ${thread.id}.`,
      call: "pthread_create()",
      log: [rules.log.thread(s, p, thread) + " Started."],
    };
  }

  function submit(s) {
    const id = ++s.submitted;
    s.queue.push(id);
    s.place[id] = { at: "ring", slot: s.rear };
    s.rear = (s.rear + 1) % CAPACITY;
    s.mutex = "Parent";
    return { ...rules.onSubmit(s, id), log: [rules.log.submit(id)] };
  }

  function takeTask(s, p, t) {
    const thread = s.workers[p].threads[t];
    const id = s.queue.shift();
    s.front = (s.front + 1) % CAPACITY;
    s.owner[id] = p;
    s.doneBy[id] = thread.id;
    s.place[id] = { at: "thread", p, t };
    s.mutex = "Thread " + thread.id;
    thread.state = "busy";
    thread.task = id;
    thread.work = 2 + Math.floor(Math.random() * 5);
    rules.onTake(s, thread);
    return {
      say: `Thread ${thread.id} takes task ${id}, the oldest in the queue, and squares ${dataFor(id).toLocaleString("en-US")}.`,
      call: "dequeue(&shared->queue, &task)",
      log: [rules.log.thread(s, p, thread) + ` Processing task ${id}.`],
    };
  }

  function finishTask(s, p, t) {
    const thread = s.workers[p].threads[t];
    const id = thread.task;
    thread.state = "idle";
    thread.task = 0;
    s.completed++;
    s.mutex = "Thread " + thread.id;
    s.workers[p].pipe.push(id);
    s.place[id] = { at: "pipe", p };
    return {
      say: `Thread ${thread.id} marks task ${id} completed and writes the result to worker ${p + 1}'s pipe.`,
      call: "write(result_fd, &message, sizeof(message))",
      log: rules.log.completed ? [rules.log.completed(s, p, thread, id)] : [],
    };
  }

  function exitThread(s, p, t) {
    const worker = s.workers[p];
    const thread = worker.threads[t];
    thread.state = "exited";
    s.mutex = "Thread " + thread.id;
    return {
      say: `Thread ${thread.id} finds no work left and exits.` +
        (allExited(worker) ? ` It was worker ${p + 1}'s last thread, so the pipe closes.` : ""),
      call: "pthread_join()",
      log: [rules.log.thread(s, p, thread) + " Exiting."],
    };
  }

  function readResult(s, p) {
    const worker = s.workers[p];
    const id = worker.pipe.shift();
    s.results++;
    s.returned[id] = true;
    s.place[id] = { at: "tray" };
    return {
      say: `The parent reads the result of task ${id} from worker ${p + 1}'s pipe and checks the square.`,
      call: "read(result_fd, &message, sizeof(message))",
      log: [rules.log.result(s, p, id)],
    };
  }

  function endOfPipe(s, p) {
    s.reading++;
    return {
      say: p + 1 < PROCESSES
        ? `Worker ${p + 1}'s pipe is closed and empty, so the parent moves on to worker ${p + 2}'s pipe.`
        : `Worker ${p + 1}'s pipe is closed and empty. Every result is in.`,
      call: "read() returned 0",
    };
  }

  function collect(s, p) {
    s.workers[p].collected = true;
    s.waited++;
    return {
      say: `The parent collects worker ${p + 1}, which exited with code 0, so no zombie is left behind.`,
      call: `waitpid(${s.workers[p].pid}, &status, 0)`,
    };
  }

  function finish(s) {
    s.finished = true;
    return { ...rules.done, log: rules.log.summary(s) };
  }

  function render() {
    const s = sim;
    $("parent-meta").textContent = "PID " + s.pid;

    ui.tray.forEach(({ row, value }, i) => {
      const id = i + 1;
      row.className = s.returned[id] ? "returned" : "";
      value.textContent = (s.returned[id] ? squareFor(id) : dataFor(id)).toLocaleString("en-US");
    });

    placeOnRing($("front"), s.front, 24);
    placeOnRing($("rear"), s.rear, 48);
    $("lock").classList.toggle("held", s.mutex !== null);
    $("lock-holder").textContent = s.mutex || "free";
    $("sem-slots").textContent = CAPACITY - s.queue.length;
    rules.renderSync(s);

    s.workers.forEach((worker, p) => {
      const view = ui.workers[p];
      view.root.classList.toggle("absent", !worker.forked);
      view.meta.textContent = !worker.forked ? "Not created yet"
        : worker.collected ? `PID ${worker.pid}, exit code 0, collected`
        : allExited(worker) ? `PID ${worker.pid}, exited`
        : `PID ${worker.pid}`;
      worker.threads.forEach((thread, t) => {
        const { cell, name, state } = view.threads[t];
        name.textContent = thread.id ? "Thread " + thread.id : "Thread";
        state.textContent = thread.state === "none" ? "not started"
          : thread.state === "busy" ? "task " + thread.task
          : thread.state === "exited" ? "exited"
          : rules.idleText(thread);
        cell.classList.toggle("asleep", Boolean(thread.asleep));
      });
    });
  }

  function slotFor(id) {
    const place = sim.place[id];
    if (place.at === "ring") return ui.ring[place.slot];
    if (place.at === "thread") return ui.workers[place.p].threads[place.t].pit;
    if (place.at === "pipe") return ui.workers[place.p].pipeSlots[sim.workers[place.p].pipe.indexOf(id)];
    return ui.tray[id - 1].pit;
  }

  function place() {
    ui.stones.forEach((stone, i) => {
      const id = i + 1;
      const inPipe = sim.place[id].at === "pipe";
      placeStone(stone, slotFor(id), inPipe ? ui.workers[0].pipe.offsetHeight - 8 : undefined);
      stone.classList.toggle("one", sim.owner[id] === 0);
      stone.classList.toggle("two", sim.owner[id] === 1);
    });
  }

  build();

  return {
    render,
    place,
    started: () => sim.workers[0].forked,
    finished: () => sim.finished,
    state: () => sim,
    reset() {
      sim = newSim();
      return rules.opening;
    },
    next() {
      let actions = [];
      while (!actions.length) {
        sim.workers.forEach((worker) => worker.threads.forEach((thread) => {
          if (thread.state === "busy") thread.work--;
        }));
        actions = enabledActions(sim);
      }
      sim.mutex = null;
      return pick(actions).run();
    },
  };
}
