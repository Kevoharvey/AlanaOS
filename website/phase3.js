"use strict";

/*
 * Phase_3/Tasks/task_01_task_scheduling.c: the same five tasks run under
 * FCFS, SJF and Round Robin. The output lines follow the C source.
 */

const QUANTUM = 2;
const ALGORITHMS = ["FCFS", "SJF", "Round Robin"];
const TYPES = ["Non-preemptive", "Non-preemptive", "Preemptive"];
const ZONES = ["Not here yet", "Ready queue", "CPU", "Finished"];
const PHASE3_TASKS = [
  { id: 1, arrival: 0, burst: 7 },
  { id: 2, arrival: 1, burst: 4 },
  { id: 3, arrival: 2, burst: 1 },
  { id: 4, arrival: 3, burst: 3 },
  { id: 5, arrival: 4, burst: 2 },
];
const TOTAL_TIME = PHASE3_TASKS.reduce((sum, task) => sum + task.burst, 0);

const phase3Demo = (() => {
  const zones = [];
  const rows = [];
  const stones = [];
  let sim;

  const average = (total) => (total / PHASE3_TASKS.length).toFixed(1);
  const names = (tasks) => tasks.length === 1 ? `Task ${tasks[0].id}`
    : `Tasks ${tasks.slice(0, -1).map((task) => task.id).join(", ")} and ${tasks[tasks.length - 1].id}`;

  function build() {
    ZONES.forEach((name, zone) => {
      const root = make("div", "zone" + (name === "CPU" ? " cpu" : ""));
      const list = make("ol");
      const pits = Array.from({ length: name === "CPU" ? 1 : PHASE3_TASKS.length }, () => make("li", "pit"));
      list.append(...pits);
      root.append(make("p", "meta", name), list);
      $("zones").append(root);
      zones[zone] = pits;
    });

    ALGORITHMS.forEach((name, i) => {
      const root = make("div", "timeline");
      const groove = make("div", "groove");
      const ticks = make("div", "ticks");
      const bar = make("div", "bar");
      bar.append(groove, ticks);
      const result = make("span", "meta");
      const title = make("div");
      title.append(make("strong", "", name), make("span", "meta", TYPES[i]));
      root.append(title, bar, result);
      $("timelines").append(root);
      rows.push({ root, groove, ticks, result });
    });

    PHASE3_TASKS.forEach((task) => stones.push(makeStone(task.id)));
  }

  const newTasks = () => PHASE3_TASKS.map((task) => ({ ...task, remaining: task.burst, start: null, finish: null }));

  function newSim() {
    return {
      algorithm: 0,
      now: 0,
      tasks: newTasks(),
      ready: [],
      arrived: 0,
      done: [],
      running: null,         // {task, from, to} while a task has the CPU
      announced: false,      // the heading for this algorithm was printed
      slices: ALGORITHMS.map(() => []),
      totals: [],
      finished: false,
    };
  }

  function addArrivals(s) {
    const added = [];
    while (s.arrived < s.tasks.length && s.tasks[s.arrived].arrival <= s.now) added.push(s.tasks[s.arrived++]);
    s.ready.push(...added);
    return added;
  }

  function begin(s) {
    if (s.totals.length) {
      s.algorithm++;
      s.now = 0;
      s.tasks = newTasks();
      s.ready = [];
      s.arrived = 0;
      s.done = [];
    }
    s.announced = true;
    addArrivals(s);
    return {
      say: [
        "FCFS, first come, first served: tasks run in the order they arrive, and each one runs until it finishes.",
        "SJF, shortest job first: the CPU goes to the ready task that needs the least time.",
        `Round Robin: each task gets at most ${QUANTUM} time units, then goes to the back of the queue.`,
      ][s.algorithm],
      call: `simulate(${["FCFS", "SJF", "ROUND_ROBIN"][s.algorithm]}, tasks)`,
      log: ["", `--- ${ALGORITHMS[s.algorithm]} ---`],
    };
  }

  function dispatch(s) {
    let position = 0;
    if (s.algorithm === 1) {
      s.ready.forEach((task, i) => { if (task.burst < s.ready[position].burst) position = i; });
    }
    const others = s.ready.length - 1;
    const [task] = s.ready.splice(position, 1);
    const slice = s.algorithm === 2 ? Math.min(QUANTUM, task.remaining) : task.remaining;
    if (task.start === null) task.start = s.now;
    s.running = { task, from: s.now, to: s.now + slice };
    s.slices[s.algorithm].push(s.running);
    const why = !others ? "is the only task ready"
      : s.algorithm === 1 ? "is the shortest task ready" : "is at the front of the queue";
    return {
      say: `Task ${task.id} ${why}, so it runs for ${slice} time unit${slice === 1 ? "" : "s"}.`,
      call: "take_next(&ready, tasks, algorithm)",
    };
  }

  function endSlice(s) {
    const { task, from, to } = s.running;
    s.running = null;
    s.now = to;
    task.remaining -= to - from;
    const added = addArrivals(s);
    const arrivals = added.length ? ` ${names(added)} arrived in the meantime.` : "";
    const time = (value) => String(value).padStart(2);
    const line = `Time ${time(from)} to ${time(to)} | Task ${task.id} | `;
    if (task.remaining === 0) {
      task.finish = to;
      s.done.push(task);
      return { say: `Task ${task.id} finishes at time ${to}.${arrivals}`, call: "task->finish = now", log: [line + "finished"] };
    }
    s.ready.push(task);
    return {
      say: `Task ${task.id} still needs ${task.remaining}, so it goes to the back of the queue.${arrivals}`,
      call: "ready.tasks[ready.count++] = index",
      log: [`${line}${task.remaining} left, back to the queue`],
    };
  }

  function report(s) {
    const totals = { wait: 0, turnaround: 0, response: 0 };
    const log = ["Task | Arrival | Burst | Finish | Wait | Turnaround | Response"];
    for (const task of s.tasks) {
      const turnaround = task.finish - task.arrival;
      const wait = turnaround - task.burst;
      const response = task.start - task.arrival;
      totals.wait += wait;
      totals.turnaround += turnaround;
      totals.response += response;
      log.push([task.id, task.arrival, task.burst, task.finish, wait, turnaround, response]
        .map((value, i) => String(value).padStart([4, 7, 5, 6, 4, 10, 8][i])).join(" | "));
    }
    s.totals.push(totals);
    s.announced = false;
    return {
      say: `${ALGORITHMS[s.algorithm]} is done. On average a task waited ${average(totals.wait)} time units, and got its first turn after ${average(totals.response)}.`,
      call: "return report(tasks)",
      log,
    };
  }

  function summary(s) {
    s.finished = true;
    return {
      say: "SJF waits least, and Round Robin gives every task its first turn soonest. There is no single best algorithm.",
      call: "return EXIT_SUCCESS",
      log: ["", "=== Scheduling Summary (averages) ===", ...s.totals.map((totals, i) =>
        `${ALGORITHMS[i].padEnd(11)} | Wait ${average(totals.wait)} | Turnaround ${average(totals.turnaround)} | Response ${average(totals.response)}`)],
    };
  }

  function next() {
    const s = sim;
    if (s.running) return endSlice(s);
    if (!s.announced) return s.totals.length === ALGORITHMS.length ? summary(s) : begin(s);
    // These tasks never leave the CPU idle, so an empty queue means all of them finished.
    return s.ready.length ? dispatch(s) : report(s);
  }

  function render() {
    const s = sim;
    $("algorithm").textContent = ALGORITHMS[s.algorithm];
    $("clock").textContent = s.running ? `Time ${s.running.from} to ${s.running.to}` : `Time ${s.now}`;
    stones.forEach((stone, i) => stone.classList.toggle("now", Boolean(s.running) && s.running.task.id === i + 1));

    rows.forEach(({ root, groove, ticks, result }, i) => {
      const totals = s.totals[i];
      root.classList.toggle("waiting", i > s.algorithm);
      result.textContent = totals ? `wait ${average(totals.wait)}, response ${average(totals.response)}`
        : s.announced && i === s.algorithm ? "running" : "not run yet";
      groove.replaceChildren(...s.slices[i].map((slice) => {
        const block = make("span", "slice" + (slice === s.running ? " now" : ""));
        const label = make("strong");
        label.append(make("span", "", "T"), String(slice.task.id));
        block.append(label, make("small", "", `${slice.from}–${slice.to}`));
        block.style.left = `${(slice.from / TOTAL_TIME) * 100}%`;
        block.style.width = `${((slice.to - slice.from) / TOTAL_TIME) * 100}%`;
        return block;
      }));
      // The times where one task stops and the next one starts.
      const times = s.slices[i].length ? [0, ...s.slices[i].map((slice) => slice.to)] : [];
      ticks.replaceChildren(...times.map((time) => {
        const tick = make("span", "", time);
        tick.style.left = `${(time / TOTAL_TIME) * 100}%`;
        return tick;
      }));
    });
  }

  function place() {
    const put = (task, zone, position) => placeStone(stones[task.id - 1], zones[zone][position]);
    sim.tasks.slice(sim.arrived).forEach((task) => put(task, 0, task.id - 1));
    sim.ready.forEach((task, i) => put(task, 1, i));
    if (sim.running) put(sim.running.task, 2, 0);
    sim.done.forEach((task, i) => put(task, 3, i));
  }

  build();

  return {
    render,
    place,
    next,
    started: () => sim.announced || sim.totals.length > 0,
    finished: () => sim.finished,
    reset() {
      sim = newSim();
      return {
        say: "Five tasks are about to arrive, one per time unit. Task 1 needs the CPU the longest.",
        call: "./bin/phase3/task_01_task_scheduling",
        log: ["=== AlanaOS Task Scheduler ===", `Tasks: ${PHASE3_TASKS.length} | Round Robin quantum: ${QUANTUM}`],
      };
    },
  };
})();

const player = createPlayer(phase3Demo);
