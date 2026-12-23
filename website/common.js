"use strict";

/*
 * Shared by every page: small helpers, the run/step/speed player,
 * stone movement, and the list of source files.
 */

const $ = (id) => document.getElementById(id);
const REPO = "https://github.com/Kevoharvey/AlanaOS/blob/main/";

function make(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}

const randomPid = () => 2000 + Math.floor(Math.random() * 6000);

/* Picks one action at random, the way a scheduler might. */
function pick(actions) {
  let roll = Math.random() * actions.reduce((sum, action) => sum + action.weight, 0);
  return actions.find((action) => (roll -= action.weight) < 0) || actions[actions.length - 1];
}

/* ---------- Stones ---------- */

const SHAPES = [
  "52% 48% 55% 45% / 48% 54% 46% 52%", "46% 54% 48% 52% / 55% 45% 53% 47%",
  "56% 44% 50% 50% / 50% 47% 53% 50%", "49% 51% 43% 57% / 46% 55% 45% 54%",
  "53% 47% 47% 53% / 57% 50% 50% 43%",
];

function makeStone(id) {
  const stone = make("div", "stone", id);
  stone.style.borderRadius = SHAPES[id % SHAPES.length];
  stone.setAttribute("aria-hidden", "true");
  $("board").append(stone);
  return stone;
}

/* Slides a stone to the centre of a slot, shrinking it if the slot is small. */
function placeStone(stone, slotNode, room) {
  const origin = $("board").getBoundingClientRect();
  const slot = slotNode.getBoundingClientRect();
  const size = stone.offsetWidth;
  const scale = Math.min(1, (room || slot.width - 4) / size);
  const x = slot.left + slot.width / 2 - origin.left - size / 2;
  const y = slot.top + slot.height / 2 - origin.top - size / 2;
  const next = `translate(${x.toFixed(1)}px, ${y.toFixed(1)}px) scale(${scale.toFixed(3)})`;
  stone.classList.toggle("moving", stone.style.transform !== next);
  stone.style.transform = next;
}

/* ---------- Player ---------- */

const STEP_MS = 380;    // time between events at 1x speed
const SPEEDS = [0.25, 0.5, 0.75, 1, 1.5, 2, 3, 4, 8];    // one per slider notch

/*
 * Drives a demo from the controls on the board. A demo provides:
 *   reset()     start from the beginning and return the opening event
 *   next()      perform one event and return it
 *   started(), finished()
 *   render()    update the board
 *   place()     move the stones to their slots
 * An event is {say, call, log}: a sentence, the matching C, and output lines.
 */
function createPlayer(demo) {
  const board = $("board");
  let timer = null;
  let stepMs = STEP_MS;

  function show(event) {
    $("say").textContent = event.say;
    $("call").textContent = event.call;
    if (event.log && event.log.length) {
      const log = $("log");
      log.append((log.textContent ? "\n" : "") + event.log.join("\n"));
      log.scrollTop = log.scrollHeight;
    }
    demo.render();
    demo.place();
    updateControls();
  }

  function updateControls() {
    const running = timer !== null;
    $("run").textContent = running ? "Pause" : demo.finished() ? "Run again" : demo.started() ? "Continue" : "Run";
    $("step").disabled = running || demo.finished();
    $("reset").disabled = !demo.started();
  }

  function step() {
    if (!demo.finished()) show(demo.next());
  }

  function pause() {
    clearInterval(timer);
    timer = null;
    $("narration").setAttribute("aria-live", "polite");
  }

  function reset() {
    pause();
    $("log").textContent = "";
    show(demo.reset());
  }

  function startTimer() {
    clearInterval(timer);
    timer = setInterval(() => {
      step();
      if (demo.finished()) {
        pause();
        updateControls();
      }
    }, stepMs);
  }

  function toggleRun() {
    if (timer !== null) {
      pause();
      updateControls();
      return;
    }
    if (demo.finished()) reset();
    // Announcing every event of a fast run would flood a screen reader.
    $("narration").setAttribute("aria-live", "off");
    startTimer();
    step();
  }

  function setSpeed() {
    const speed = SPEEDS[$("speed").value];
    stepMs = STEP_MS / speed;
    $("speed-value").textContent = speed + "x";
    $("speed").setAttribute("aria-valuetext", speed + "x");
    // Stones travel in step with the events, within limits the eye can follow.
    board.style.setProperty("--move", Math.round(Math.min(900, Math.max(80, stepMs * 1.2))) + "ms");
    if (timer !== null) startTimer();
  }

  board.classList.add("no-motion");
  setSpeed();
  reset();

  new ResizeObserver(() => {
    board.classList.add("no-motion");
    demo.place();
    requestAnimationFrame(() => requestAnimationFrame(() => board.classList.remove("no-motion")));
  }).observe(board);

  $("run").addEventListener("click", toggleRun);
  $("step").addEventListener("click", step);
  $("reset").addEventListener("click", reset);
  $("speed").addEventListener("input", setSpeed);

  return { step, reset };
}

/* ---------- Source list and copy button ---------- */

const PIECES = {
  1: [
    ["Process creation", "Phase_1/Tasks/task_01_process_creation.c", "One parent creates two children with fork()."],
    ["Process execution", "Phase_1/Tasks/task_02_process_execution.c", "A child becomes another program with execvp()."],
    ["Waiting", "Phase_1/Tasks/task_03_process_synchronization.c", "The parent waits with and without blocking."],
    ["Process tracking", "Phase_1/Tasks/task_04_process_tracking.c", "A table records each child and how it ended."],
  ],
  2: [
    ["Task queue", "Phase_2/Tasks/task_01_shared_task_queue.c", "A circular queue, first in, first out."],
    ["Pipes", "Phase_2/Tasks/task_02_ipc_communication.c", "Two workers receive tasks and send back results."],
    ["Worker threads", "Phase_2/Tasks/task_03_worker_threads.c", "Four threads each do one calculation."],
    ["Mutex, semaphore", "Phase_2/Tasks/task_04_mutex_semaphore.c", "Threads share a counter without losing updates."],
    ["Worker sync", "Phase_2/Tasks/task_05_worker_synchronization.c", "One producer feeds four consumer threads."],
  ],
  3: [
    ["Task scheduling", "Phase_3/Tasks/task_01_task_scheduling.c", "FCFS, SJF and Round Robin share one CPU between five tasks."],
    ["Memory tracking", "Phase_3/Tasks/task_02_memory_allocation.c", "Every malloc() is counted and matched with a free()."],
    ["Page replacement", "Phase_3/Tasks/task_03_page_replacement.c", "FIFO and LRU choose which page leaves memory."],
    ["File storage", "Phase_3/Tasks/task_04_file_storage.c", "Task records, logs and results are saved to files."],
  ],
};

/* Fills a list marked data-phases="1 2" with links to the task programs. */
function showPieces() {
  const list = $("pieces");
  for (const phase of list.dataset.phases.split(" ")) {
    for (const [name, path, text] of PIECES[phase]) {
      const row = make("div");
      const term = make("dt");
      const link = make("a", "", name);
      link.href = REPO + path;
      term.append(link);
      row.append(term, make("dd", "", text));
      list.append(row);
    }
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

showPieces();
$("copy").addEventListener("click", copyCommands);
