"use strict";

/*
 * src/interactive_demo/child_process_tasks.c: the task menu. Validation rules,
 * results and output lines follow the C source.
 */

const SAMPLE_PATH = "data/word_count_sample.txt";
const SAMPLE = "Operating systems create and manage processes.\nEach independent task runs in a child process.";
const ULLONG_MAX = 2n ** 64n - 1n;
const LONG_MAX = 2n ** 63n - 1n;
const NAMES = { 1: "SUM", 2: "FACTORIAL", 3: "WORD_COUNT", 4: "PROCESS_LIST" };

const menu = { pid: randomPid(), taskId: 0 };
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

$("text").value = SAMPLE;
$("task-log").textContent = `Mini OS parent process started. PID: ${menu.pid} | Parent PID (shell): ${menu.shell}`;
updateForm();
$("task-form").addEventListener("submit", startTask);
$("task-form").addEventListener("change", (event) => { if (event.target.name === "task") updateForm(); });
