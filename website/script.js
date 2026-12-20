"use strict";

/*
 * Part 1 simulates Final_Integration/mini_os.c one event at a time.
 * Part 2 simulates src/interactive_demo/child_process_tasks.c.
 * Constants, validation rules and log lines follow the C sources.
 */

const $ = (id) => document.getElementById(id);
const REPO = "https://github.com/Kevoharvey/AlanaOS/blob/main/";

function make(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}

/* ---------- Part 1: mini_os ---------- */

const TASKS = 10;
const CAPACITY = 10;
const PROCESSES = 2;
const THREADS = 3;
const STEP_MS = 380;    // time between events at 1x speed
const SPEEDS = [0.25, 0.5, 0.75, 1, 1.5, 2, 3, 4, 8];    // one per slider notch

const SHAPES = [
  "52% 48% 55% 45% / 48% 54% 46% 52%", "46% 54% 48% 52% / 55% 45% 53% 47%",
  "56% 44% 50% 50% / 50% 47% 53% 50%", "49% 51% 43% 57% / 46% 55% 45% 54%",
  "53% 47% 47% 53% / 57% 50% 50% 43%",
];

const board = $("board");
const ui = { tray: [], ring: [], workers: [], stones: [] };
let sim;
let timer = null;
let stepMs = STEP_MS;

const dataFor = (id) => 1000000 + id;
const squareFor = (id) => BigInt(dataFor(id)) ** 2n;

function buildBoard() {
  for (let id = 1; id <= TASKS; id++) {
    const row = make("li");
    const pit = make("div", "pit");
    const value = make("span", "value");
    row.append(pit, value);
    $("tray").append(row);
    ui.tray.push({ row, pit, value });

    const stone = make("div", "stone", id);
    stone.style.borderRadius = SHAPES[id % SHAPES.length];
    stone.setAttribute("aria-hidden", "true");
    board.append(stone);
    ui.stones.push(stone);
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
    for (let t = 0; t < THREADS; t++) {
      const cell = make("div", "thread");
      const pit = make("div", "pit");
      const name = make("span");
      const state = make("span", "state");
      cell.append(pit, name, state);
      threadRow.append(cell);
      threads.push({ pit, name, state });
    }
    const pipeWrap = make("div", "pipe-wrap");
    const pipe = make("div", "pipe");
    const pipeSlots = Array.from({ length: TASKS }, () => make("i"));
    pipe.append(...pipeSlots);
    pipeWrap.append(make("span", "", "Result pipe"), pipe);
    root.append(title, meta, threadRow, pipeWrap);
    $("workers").append(root);
    ui.workers.push({ root, meta, threads, pipeSlots });
  }
}

function placeOnRing(node, index, radius) {
  const angle = (index / CAPACITY) * 2 * Math.PI - Math.PI / 2;
  node.style.left = 50 + radius * Math.cos(angle) + "%";
  node.style.top = 50 + radius * Math.sin(angle) + "%";
}

function newSim() {
  const pid = 2000 + Math.floor(Math.random() * 6000);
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
    semTasks: 0,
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
      ready: false,
      collected: false,
      pipe: [],
      threads: Array.from({ length: THREADS }, () => ({ id: 0, state: "none", task: 0, work: 0 })),
    })),
  };
}

const closed = (worker) => worker.threads.every((thread) => thread.state === "exited");

/* Every action that could legally happen next, with a scheduling weight. */
function enabledActions(s) {
  const actions = [];
  // The parent is already running while new workers start up, so it gets a head start.
  const add = (weight, run) => actions.push({ weight, run });

  const unforked = s.workers.findIndex((worker) => !worker.forked);
  if (unforked !== -1) {
    add(5, () => fork(s, unforked));
  } else if (s.submitted < TASKS) {
    if (s.queue.length < CAPACITY) add(8, () => submit(s));
  } else if (!s.shutdown) {
    add(3, () => shutdown(s));
  } else if (s.reading < PROCESSES) {
    // The parent drains pipe 1 until it closes, and only then reads pipe 2.
    const worker = s.workers[s.reading];
    if (worker.pipe.length) add(2, () => readResult(s, s.reading));
    else if (closed(worker)) add(4, () => endOfPipe(s, s.reading));
  } else if (s.waited < PROCESSES) {
    add(1, () => collect(s, s.waited));
  } else if (!s.finished) {
    add(1, () => summary(s));
  }

  s.workers.forEach((worker, p) => {
    if (!worker.forked) return;
    if (!worker.ready) return add(1.5, () => exec(s, p));
    worker.threads.forEach((thread, t) => {
      if (thread.state === "none") add(1, () => startThread(s, p, t));
      else if (thread.state === "busy" && thread.work <= 0) add(2, () => finishTask(s, p, t));
      else if (thread.state === "idle" && s.semTasks > 0) {
        if (s.queue.length) add(1, () => takeTask(s, p, t));
        else if (s.shutdown) add(1, () => exitThread(s, p, t));
      }
    });
  });
  return actions;
}

function pick(actions) {
  let roll = Math.random() * actions.reduce((sum, action) => sum + action.weight, 0);
  return actions.find((action) => (roll -= action.weight) < 0) || actions[actions.length - 1];
}

function advance() {
  if (sim.finished) return;
  let actions = [];
  while (!actions.length) {
    sim.workers.forEach((worker) => worker.threads.forEach((thread) => {
      if (thread.state === "busy") thread.work--;
    }));
    actions = enabledActions(sim);
  }
  sim.mutex = null;
  const event = pick(actions).run();
  $("say").textContent = event.say;
  $("call").textContent = event.call;
  print(event.log || []);
  render();
}

function fork(s, p) {
  const worker = s.workers[p];
  worker.forked = true;
  return {
    say: `The parent copies itself to create worker ${p + 1}.`,
    call: "fork()",
    log: [`[Main] Worker process ${p + 1} started: PID ${worker.pid}, PPID ${s.pid}.`],
  };
}

function exec(s, p) {
  const worker = s.workers[p];
  worker.ready = true;
  return {
    say: `Worker ${p + 1} restarts the program in worker mode. Its PID stays the same.`,
    call: "execvp(program_path, worker_arguments)",
    log: [
      `[Child ${p + 1}] PID ${worker.pid}, PPID ${s.pid}; execvp() worker mode.`,
      `[Worker process ${p + 1}] PID ${worker.pid}, PPID ${s.pid}; PID preserved across execvp().`,
    ],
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
    log: [`[Worker thread ${thread.id} | PID ${s.workers[p].pid}] Started.`],
  };
}

function submit(s) {
  const id = ++s.submitted;
  s.queue.push(id);
  s.place[id] = { at: "ring", slot: s.rear };
  s.rear = (s.rear + 1) % CAPACITY;
  s.semTasks++;
  s.mutex = "Parent";
  return {
    say: `The parent locks the queue, adds task ${id}, and signals that work is ready.`,
    call: "sem_post(available_tasks)",
    log: [`[Main] Submitted task ${id} (square task ${id}).`],
  };
}

function shutdown(s) {
  s.shutdown = true;
  s.semTasks += PROCESSES * THREADS;
  s.mutex = "Parent";
  return {
    say: "All tasks are submitted. The parent sends six more signals so every thread can wake up and leave.",
    call: "shared->shutdown = 1",
  };
}

function takeTask(s, p, t) {
  const thread = s.workers[p].threads[t];
  const id = s.queue.shift();
  s.front = (s.front + 1) % CAPACITY;
  s.semTasks--;
  s.owner[id] = p;
  s.doneBy[id] = thread.id;
  s.place[id] = { at: "thread", p, t };
  s.mutex = "Thread " + thread.id;
  thread.state = "busy";
  thread.task = id;
  thread.work = 2 + Math.floor(Math.random() * 5);
  return {
    say: `Thread ${thread.id} takes task ${id}, the oldest in the queue, and squares ${dataFor(id).toLocaleString("en-US")}.`,
    call: "dequeue(&shared->queue, &task)",
    log: [`[Worker thread ${thread.id} | PID ${s.workers[p].pid}] Processing task ${id}.`],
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
  };
}

function exitThread(s, p, t) {
  const worker = s.workers[p];
  const thread = worker.threads[t];
  thread.state = "exited";
  s.semTasks--;
  s.mutex = "Thread " + thread.id;
  return {
    say: `Thread ${thread.id} wakes, finds the queue empty, and exits.` +
      (closed(worker) ? ` Worker ${p + 1} has no threads left, so it closes its pipe.` : ""),
    call: "pthread_join()",
    log: [`[Worker thread ${thread.id} | PID ${worker.pid}] Exiting.`],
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
    log: [`[Result] Task ${id} | Worker PID ${worker.pid} | Thread ${s.doneBy[id]} | Result ${squareFor(id)} | COMPLETED`],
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

function summary(s) {
  s.finished = true;
  return {
    say: "Passed. Ten tasks submitted, ten results checked, none missing and none duplicated.",
    call: "shm_unlink(shared_name)",
    log: [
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
  };
}

function print(lines) {
  if (!lines.length) return;
  const log = $("log");
  log.append((log.textContent ? "\n" : "") + lines.join("\n"));
  log.scrollTop = log.scrollHeight;
}

const THREAD_STATES = { none: "not started", idle: "waiting", exited: "exited" };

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
  $("sem-tasks").textContent = s.semTasks;
  $("sem-slots").textContent = CAPACITY - s.queue.length;

  s.workers.forEach((worker, p) => {
    const view = ui.workers[p];
    view.root.classList.toggle("absent", !worker.forked);
    view.meta.textContent = !worker.forked ? "Not created yet"
      : worker.collected ? `PID ${worker.pid}, exit code 0, collected`
      : closed(worker) ? `PID ${worker.pid}, exited`
      : `PID ${worker.pid}`;
    worker.threads.forEach((thread, t) => {
      view.threads[t].name.textContent = thread.id ? "Thread " + thread.id : "Thread";
      view.threads[t].state.textContent = thread.state === "busy" ? "task " + thread.task : THREAD_STATES[thread.state];
    });
  });

  positionStones();
  updateControls();
}

function slotFor(id) {
  const place = sim.place[id];
  if (place.at === "ring") return ui.ring[place.slot];
  if (place.at === "thread") return ui.workers[place.p].threads[place.t].pit;
  if (place.at === "pipe") return ui.workers[place.p].pipeSlots[sim.workers[place.p].pipe.indexOf(id)];
  return ui.tray[id - 1].pit;
}

function positionStones() {
  const origin = board.getBoundingClientRect();
  ui.stones.forEach((stone, i) => {
    const id = i + 1;
    const slot = slotFor(id).getBoundingClientRect();
    const size = stone.offsetWidth;
    const inPipe = sim.place[id].at === "pipe";
    const room = inPipe ? ui.workers[0].pipeSlots[0].parentElement.offsetHeight - 8 : slot.width - 4;
    const scale = Math.min(1, room / size);
    const x = slot.left + slot.width / 2 - origin.left - size / 2;
    const y = slot.top + slot.height / 2 - origin.top - size / 2;
    const next = `translate(${x.toFixed(1)}px, ${y.toFixed(1)}px) scale(${scale.toFixed(3)})`;
    stone.classList.toggle("moving", stone.style.transform !== next);
    stone.style.transform = next;
    stone.classList.toggle("one", sim.owner[id] === 0);
    stone.classList.toggle("two", sim.owner[id] === 1);
  });
}

function updateControls() {
  const running = timer !== null;
  $("run").textContent = running ? "Pause" : sim.finished ? "Run again" : sim.workers[0].forked ? "Continue" : "Run";
  $("step").disabled = running || sim.finished;
  $("reset").disabled = !sim.workers[0].forked;
}

function pause() {
  clearInterval(timer);
  timer = null;
  $("narration").setAttribute("aria-live", "polite");
}

function reset() {
  pause();
  sim = newSim();
  $("log").textContent = "";
  print(["=== AlanaOS Mini OS Task Manager ==="]);
  $("say").textContent = "Ten numbers are waiting to be squared. Run the program, or step through it one event at a time.";
  $("call").textContent = "./bin/final/mini_os";
  render();
}

function toggleRun() {
  if (timer !== null) {
    pause();
    updateControls();
    return;
  }
  if (sim.finished) reset();
  // Announcing every event of a fast run would flood a screen reader.
  $("narration").setAttribute("aria-live", "off");
  startTimer();
  advance();
}

function startTimer() {
  clearInterval(timer);
  timer = setInterval(() => {
    advance();
    if (sim.finished) {
      pause();
      updateControls();
    }
  }, stepMs);
}

function setSpeed() {
  const speed = SPEEDS[$("speed").value];
  const label = speed + "x";
  stepMs = STEP_MS / speed;
  $("speed-value").textContent = label;
  $("speed").setAttribute("aria-valuetext", label);
  // Stones travel in step with the events, within limits the eye can follow.
  board.style.setProperty("--move", Math.round(Math.min(900, Math.max(80, stepMs * 1.2))) + "ms");
  if (timer !== null) startTimer();
}

/* ---------- Part 2: interactive menu ---------- */

const SAMPLE_PATH = "data/word_count_sample.txt";
const SAMPLE = "Operating systems create and manage processes.\nEach independent task runs in a child process.";
const ULLONG_MAX = 2n ** 64n - 1n;
const LONG_MAX = 2n ** 63n - 1n;
const NAMES = { 1: "SUM", 2: "FACTORIAL", 3: "WORD_COUNT", 4: "PROCESS_LIST" };

const menu = { pid: 2000 + Math.floor(Math.random() * 6000), taskId: 0 };
menu.shell = menu.pid - 14;
menu.nextPid = menu.pid + 1;

const selectedTask = () => Number(document.querySelector('input[name="task"]:checked').value);

/* Accepts what read_long() accepts: an integer, with trailing blanks allowed. */
function parseLong(text) {
  const match = /^\s*([+-]?\d+)[ \t]*$/.exec(text);
  if (!match) return null;
  const value = BigInt(match[1].replace("+", ""));
  return value > LONG_MAX || value < -LONG_MAX - 1n ? null : value;
}

function compute(type, input) {
  if (type === 1) {
    if (input < 1n) return { error: "N must be a positive number." };
    const value = (input * (input + 1n)) / 2n;
    return value > ULLONG_MAX ? { error: "sum overflow detected." } : { label: `sum from 1 to ${input}`, value };
  }
  if (type === 2) {
    if (input < 0n || input > 20n) return { error: "factorial input must be between 0 and 20." };
    let value = 1n;
    for (let n = 2n; n <= input; n++) value *= n;
    return { label: `factorial of ${input}`, value };
  }
  const words = input.split(/[ \t\n\v\f\r]+/).filter(Boolean).length;
  return { label: `words in '${input === SAMPLE ? SAMPLE_PATH : "your_text.txt"}'`, value: BigInt(words) };
}

function showAnswer(label, value) {
  $("answer-label").textContent = label;
  $("answer-value").textContent = value;
}

const sentence = (text) => text[0].toUpperCase() + text.slice(1);

function startTask(event) {
  event.preventDefault();
  const type = selectedTask();
  const log = $("task-log");

  let input = type === 3 ? $("text").value : null;
  if (type < 3) {
    input = parseLong($("number").value);
    if (input === null) {
      showAnswer("No worker was created", "Enter a whole number.");
      log.textContent = "Invalid number.";
      $("number").focus();
      return;
    }
  }

  const id = ++menu.taskId;
  const pid = menu.nextPid++;
  const name = NAMES[type];

  if (type === 4) {
    const row = (a, b, c, d) => `${String(a).padStart(5)} ${String(b).padStart(5)} ${c.padEnd(4)} ${d}`;
    showAnswer(`Child ${pid} became ps`, "Two processes, no zombies");
    log.textContent = [
      `Parent ${menu.pid} created child ${pid} for task ${id} (${name}).`,
      `Child ${pid} started task ${id} (${name}). Parent PID: ${menu.pid}`,
      `Child ${pid}: replacing itself with 'ps' using execvp().`,
      "",
      row("PID", "PPID", "STAT", "COMM"),
      row(menu.pid, menu.shell, "S", "child_process_tasks"),
      row(pid, menu.pid, "R", "ps"),
      `Parent ${menu.pid} collected child ${pid} (task ${id}, ${name}): COMPLETED, exit code 0.`,
    ].join("\n");
    return;
  }

  const result = compute(type, input);
  const failed = Boolean(result.error);
  showAnswer(
    failed ? `Worker ${pid} failed with exit code 1` : `Worker ${pid}: ${result.label}`,
    failed ? sentence(result.error) : result.value.toLocaleString("en-US"),
  );
  log.textContent = [
    `Parent ${menu.pid} created worker ${pid} for task ${id} (${name}).`,
    `Parent ${menu.pid} sent task ${id} to worker ${pid} through the request pipe.`,
    `Worker ${pid} received task ${id} (${name}) from parent ${menu.pid} through the request pipe.`,
    `Parent ${menu.pid} received from worker ${pid} through the result pipe (task ${id}, ${name}): ` +
      (failed ? `FAILED, ${result.error}` : `${result.label} = ${result.value}`),
    `Parent ${menu.pid} collected child ${pid} (task ${id}, ${name}): ` +
      (failed ? "FAILED, exit code 1." : "COMPLETED, exit code 0."),
  ].join("\n");
}

function updateForm() {
  const type = selectedTask();
  $("number-field").hidden = type > 2;
  $("text-field").hidden = type !== 3;
  $("ps-hint").hidden = type !== 4;
  if (type === 1) {
    $("number-label").textContent = "Enter a positive N";
    $("number").value = "100";
    $("number-hint").textContent = "Try 0 to see a worker fail.";
  } else if (type === 2) {
    $("number-label").textContent = "Enter N (0-20)";
    $("number").value = "5";
    $("number-hint").textContent = "Try 21 to see a worker fail. Its answer would not fit in 64 bits.";
  }
}

/* ---------- Source index and copy button ---------- */

const PIECES = [
  ["Process creation", "Phase_1/Tasks/task_01_process_creation.c", "One parent creates two children with fork()."],
  ["Process execution", "Phase_1/Tasks/task_02_process_execution.c", "A child becomes another program with execvp()."],
  ["Waiting", "Phase_1/Tasks/task_03_process_synchronization.c", "The parent waits with and without blocking."],
  ["Process tracking", "Phase_1/Tasks/task_04_process_tracking.c", "A table records each child and how it ended."],
  ["Task queue", "Phase_2/Tasks/task_01_shared_task_queue.c", "A circular queue, first in, first out."],
  ["Pipes", "Phase_2/Tasks/task_02_ipc_communication.c", "Two workers receive tasks and send back results."],
  ["Worker threads", "Phase_2/Tasks/task_03_worker_threads.c", "Four threads each do one calculation."],
  ["Mutex, semaphore", "Phase_2/Tasks/task_04_mutex_semaphore.c", "Threads share a counter without losing updates."],
  ["Worker sync", "Phase_2/Tasks/task_05_worker_synchronization.c", "One producer feeds four consumer threads."],
];

function buildPieces() {
  for (const [name, path, text] of PIECES) {
    const row = make("div");
    const term = make("dt");
    const link = make("a", "", name);
    link.href = REPO + path;
    term.append(link);
    row.append(term, make("dd", "", text));
    $("pieces").append(row);
  }
}

async function copyCommands() {
  const button = $("copy");
  try {
    await navigator.clipboard.writeText($("commands").textContent);
    button.textContent = "Copied";
  } catch {
    getSelection().selectAllChildren($("commands"));
    button.textContent = "Selected, press copy";
  }
  setTimeout(() => { button.textContent = "Copy commands"; }, 2000);
}

/* ---------- Start ---------- */

buildBoard();
buildPieces();
$("text").value = SAMPLE;
$("task-log").textContent = `Mini OS parent process started. PID: ${menu.pid} | Parent PID (shell): ${menu.shell}`;
updateForm();
board.classList.add("no-motion");
setSpeed();
reset();

new ResizeObserver(() => {
  board.classList.add("no-motion");
  positionStones();
  requestAnimationFrame(() => requestAnimationFrame(() => board.classList.remove("no-motion")));
}).observe(board);

$("run").addEventListener("click", toggleRun);
$("step").addEventListener("click", advance);
$("reset").addEventListener("click", reset);
$("speed").addEventListener("input", setSpeed);
$("task-form").addEventListener("submit", startTask);
$("task-form").addEventListener("change", (event) => { if (event.target.name === "task") updateForm(); });
$("copy").addEventListener("click", copyCommands);
