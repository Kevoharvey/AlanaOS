"use strict";

/*
 * Phase_1/phase1_integrated.c: a parent creates four children that end in
 * different ways, checks one without blocking, then collects all of them.
 */

const STAGES = ["Not created", "Copy of parent", "Worker program", "Zombie", "Collected"];
const PROGRAM = "./bin/phase1/phase1_integrated";
const PHASE1_TASKS = [
  { name: "long successful worker", title: "Runs for 1.25 seconds", mode: "long" },
  { name: "nonzero worker exit", title: "Returns an error", mode: "fail" },
  { name: "signal-terminated worker", title: "Kills itself", mode: "signal" },
  { name: "execvp failure", title: "Program not found", mode: null },
];

const phase1Demo = (() => {
  const lanes = [];
  let sim;

  function build() {
    const head = make("div", "lane-head");
    const stages = make("div", "lane-stages");
    stages.append(...STAGES.map((stage) => make("span", "", stage)));
    head.append(make("span"), stages, make("span", "", "Parent's record"));
    $("lanes").append(head);

    PHASE1_TASKS.forEach((task, i) => {
      const root = make("div", "lane");
      const info = make("div", "lane-info");
      const meta = make("span", "meta");
      info.append(make("strong", "", task.title), meta);
      const pits = STAGES.map(() => make("div", "pit"));
      const track = make("div", "lane-track");
      track.append(...pits);
      const record = make("div", "lane-record");
      const status = make("strong");
      const detail = make("span", "meta");
      record.append(status, detail);
      root.append(info, track, record);
      $("lanes").append(root);

      const stone = makeStone(i + 1);
      // Drawn cracks: one chips a stone that failed, the other splits it in two.
      stone.insertAdjacentHTML("beforeend",
        '<svg viewBox="0 0 44 44"><path class="chip" d="M31 -1 27 9l6 5-5 8"/><path class="split" d="M33 -1 27 12l6 8-7 11 4 14"/></svg>');

      lanes.push({ pits, meta, stone, status, detail });
    });
  }

  function newSim() {
    const pid = randomPid();
    return {
      pid,
      finished: false,
      forked: 0,
      checked: false,
      waitingFor: null,      // index of the child the parent is blocked on
      nextWait: 0,
      tabled: false,
      children: PHASE1_TASKS.map((task, i) => ({
        ...task,
        id: i + 1,
        pid: pid + 1 + i,
        stage: 0,
        ending: null,        // {code} or {signal} once the process has ended
        tried: false,        // execvp() was called
        // What the parent has written down about this child.
        record: { status: "PENDING", pid: null, code: null, signal: null, collection: "NOT STARTED" },
      })),
    };
  }

  function table(s, heading) {
    const row = (...cells) => [8, 8, 8, 12, 10, 8, 14].map((width, i) => String(cells[i]).padEnd(width)).join(" ") + " " + cells[7];
    return [
      "",
      `=== ${heading} ===`,
      row("TASK ID", "PID", "PPID", "STATUS", "EXIT CODE", "SIGNAL", "COLLECTION", "TASK"),
      ...s.children.map(({ id, name, record }) =>
        row(id, record.pid ?? "-", s.pid, record.status, record.code ?? "N/A", record.signal ?? "-", record.collection, name)),
    ];
  }

  function enabledActions(s) {
    const actions = [];
    const add = (weight, run) => actions.push({ weight, run });

    if (s.forked < s.children.length) add(2, () => fork(s));
    else if (!s.checked) add(2, () => checkWithoutBlocking(s));
    else if (s.waitingFor !== null) {
      if (s.children[s.waitingFor].ending) add(3, () => collect(s, s.waitingFor));
    } else if (s.nextWait < s.children.length) add(3, () => block(s));
    else if (!s.tabled) add(1, () => finalTable(s));
    else add(1, () => summary(s));

    s.children.forEach((child) => {
      if (child.stage === 1 && !child.tried) add(1, () => exec(s, child));
      else if (child.tried && !child.ending) {
        // Task 1 works for 1.25 seconds. The others need microseconds, so they always end first.
        const othersEnded = s.children.every((other) => other === child || other.ending);
        if (child.id !== 1 || (othersEnded && s.waitingFor === 0)) add(1, () => end(s, child));
      }
    });
    return actions;
  }

  function fork(s) {
    const child = s.children[s.forked++];
    child.stage = 1;
    child.record = { ...child.record, status: "RUNNING", pid: child.pid, collection: "PENDING" };
    return {
      say: `The parent copies itself to create task ${child.id}, and writes down PID ${child.pid}.`,
      call: "fork()",
      log: [
        `[PARENT] Creating Task ${child.id} (${child.name}).`,
        `[PARENT] Recorded Task ${child.id} PID ${child.pid} | PPID: ${s.pid}`,
      ],
    };
  }

  function exec(s, child) {
    child.tried = true;
    const before = `[CHILD] Task ${child.id} before execvp() | PID: ${child.pid} | PPID: ${s.pid}`;
    if (!child.mode) {
      return {
        say: `Task ${child.id} asks for a program that doesn't exist, so execvp() fails and the copy keeps running.`,
        call: "execvp(bad_args[0], bad_args)",
        log: [before, `[CHILD] Demonstrating execvp() failure for Task ${child.id}.`,
          "[CHILD] execvp failed: No such file or directory"],
      };
    }
    child.stage = 2;
    return {
      say: `Task ${child.id} replaces itself with the worker program. Its PID is still ${child.pid}.`,
      call: "execvp(executable_path, worker_args)",
      log: [before, `[CHILD] execvp() launching worker mode '${child.mode}' in ${PROGRAM}.`,
        `[WORKER] Task ${child.id} mode=${child.mode} | PID after exec: ${child.pid} | PPID: ${s.pid} | expected PID: ${child.pid} | PID preserved: YES`],
    };
  }

  function end(s, child) {
    child.stage = 3;
    const unaware = ` It's a zombie until the parent collects it, so the record still says ${child.record.status}.`;
    if (child.id === 1) {
      child.ending = { code: 0 };
      // The C loop adds (i % 97) + 1 and checks the clock every 16,384 rounds.
      const rounds = 16384 * (40000 + Math.floor(Math.random() * 6000));
      const rest = rounds % 97;
      const checksum = Math.floor(rounds / 97) * 4753 + (rest * (rest + 1)) / 2;
      return {
        say: "Task 1 finishes its long calculation and exits with code 0.",
        call: "return EXIT_SUCCESS",
        log: [`[WORKER] Long calculation finished | iterations: ${rounds} | checksum: ${checksum}`],
      };
    }
    if (child.id === 2) {
      child.ending = { code: 7 };
      return {
        say: "Task 2 exits with code 7." + unaware,
        call: "return WORKER_FAILURE_CODE",
        log: ["[WORKER] Failure demonstration calculated sum 1..100 = 5050; returning 7."],
      };
    }
    if (child.id === 3) {
      child.ending = { signal: 15 };
      return {
        say: "Task 3 sends itself SIGTERM." + unaware,
        call: "kill(getpid(), SIGTERM)",
        log: ["[WORKER] Signal demonstration calculated 10! = 3628800; sending SIGTERM."],
      };
    }
    child.ending = { code: 127 };
    return {
      say: "Task 4 exits with code 127." + unaware,
      call: "_exit(EXEC_FAILURE_CODE)",
    };
  }

  function checkWithoutBlocking(s) {
    s.checked = true;
    return {
      say: "The parent asks about task 1 without waiting. It's still running, so the parent carries on.",
      call: `waitpid(${s.children[0].pid}, &wait_status, WNOHANG)`,
      log: [...table(s, "AFTER FORK AND EXEC LAUNCH"),
        `[PARENT] WNOHANG: Task 1 PID ${s.children[0].pid} is still running; parent did not block.`],
    };
  }

  function block(s) {
    const child = s.children[s.nextWait];
    s.waitingFor = s.nextWait++;
    return {
      say: child.ending
        ? `The parent waits for task ${child.id}. It has already ended, so the answer comes straight back.`
        : `The parent now waits for task ${child.id} and does nothing else until it ends.`,
      call: `waitpid(${child.pid}, &wait_status, 0)`,
      log: [`[PARENT] Blocking waitpid() for Task ${child.id} PID ${child.pid}.`],
    };
  }

  function collect(s, index) {
    const child = s.children[index];
    const { code, signal } = child.ending;
    s.waitingFor = null;
    child.stage = 4;
    child.record = {
      ...child.record,
      status: signal ? "TERMINATED" : code === 0 ? "COMPLETED" : "FAILED",
      code: code ?? null,
      signal: signal ?? null,
      collection: "COLLECTED",
    };
    return {
      say: signal
        ? `The parent collects task ${child.id}. Signal ${signal} ended it, so there is no exit code.`
        : `The parent collects task ${child.id} and records exit code ${code}.`,
      call: signal ? "WTERMSIG(wait_status)" : "WEXITSTATUS(wait_status)",
      log: [signal
        ? `[PARENT] Task ${child.id} PID ${child.pid} terminated by signal ${signal}.`
        : `[PARENT] Task ${child.id} PID ${child.pid} exited normally with code ${code}.`],
    };
  }

  function finalTable(s) {
    s.tabled = true;
    return {
      say: "Every child is collected, so the parent's record finally matches what happened.",
      call: "print_process_table(heading, processes)",
      log: table(s, "FINAL PROCESS TRACKING TABLE"),
    };
  }

  function summary(s) {
    s.finished = true;
    return {
      say: "Passed. All four children ended the way they were meant to, and none is left as a zombie.",
      call: "return EXIT_SUCCESS",
      log: ["", "=== FINAL SUMMARY ===", "Total Processes: 4", "Created Processes: 4", "Completed Processes: 1",
        "Failed Processes: 2", "Signal-Terminated Processes: 1", "Collected Processes: 4", "WNOHANG Check: PASSED",
        "Expected Scenarios: 4/4", "Overall Result: PASSED"],
    };
  }

  function render() {
    const s = sim;
    $("parent-meta").textContent = `PID ${s.pid}, ` + (
      s.finished ? "finished"
      : s.waitingFor !== null ? `blocked until it can collect task ${s.waitingFor + 1}`
      : s.forked ? "running" : "ready to start");

    s.children.forEach((child, i) => {
      const { meta, stone, status, detail } = lanes[i];
      const { record } = child;
      meta.textContent = child.stage ? `PID ${child.pid}, ${STAGES[child.stage].toLowerCase()}` : "Not created yet";
      stone.classList.toggle("program", child.stage >= 2 && child.mode !== null);
      stone.classList.toggle("failed", Boolean(child.ending && child.ending.code));
      stone.classList.toggle("killed", Boolean(child.ending && child.ending.signal));
      status.textContent = record.status;
      detail.textContent = record.collection !== "COLLECTED" ? "no exit code yet"
        : record.signal ? `signal ${record.signal}` : `exit code ${record.code}`;
    });
  }

  function place() {
    sim.children.forEach((child, i) => placeStone(lanes[i].stone, lanes[i].pits[child.stage]));
  }

  build();

  return {
    render,
    place,
    started: () => sim.forked > 0,
    finished: () => sim.finished,
    state: () => sim,
    reset() {
      sim = newSim();
      return {
        say: "Four tasks are waiting, and three of them are meant to go wrong. Run the program, or step through it.",
        call: PROGRAM,
        log: [`[MAIN] Phase 1 integrated manager started | PID: ${sim.pid}`,
          `[MAIN] Worker executable path: ${PROGRAM}`, ...table(sim, "INITIAL PROCESS RECORDS")],
      };
    },
    next: () => pick(enabledActions(sim)).run(),
  };
})();

const player = createPlayer(phase1Demo);
