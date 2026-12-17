import os
import queue
import re
import shlex
import subprocess
import threading
import tkinter as tk
from pathlib import Path
from tkinter import ttk


TASK_COUNT = 10
PROCESS_COUNT = 2
THREAD_COUNT = 6
OUTPUT_PATH = "/tmp/alanos_mini_os"
COMPILE_ARGS = [
    "gcc",
    "-Wall",
    "-Wextra",
    "-std=c11",
    "Final_Integration/mini_os.c",
    "-o",
    OUTPUT_PATH,
    "-pthread",
    "-lrt",
]

COLORS = {
    "background": "#0b1220",
    "panel": "#121c2e",
    "panel_alt": "#172338",
    "border": "#263650",
    "text": "#e7edf7",
    "muted": "#91a2ba",
    "accent": "#58c4dd",
    "green": "#54d69a",
    "yellow": "#f2bd62",
    "red": "#ef7474",
}


class AlanaOSDashboard:
    def __init__(self, root):
        self.root = root
        self.root.title("ALANA OS – MINI OPERATING SYSTEM")
        self.root.geometry("1450x920")
        self.root.minsize(1120, 760)
        self.root.configure(background=COLORS["background"])

        self.project_root = Path(__file__).resolve().parents[1]
        self.events = queue.Queue()
        self.process_lock = threading.Lock()
        self.active_process = None
        self.running = False
        self.closing = False

        self.process_by_pid = {}
        self.active_task_by_thread = {}
        self.finished_threads = set()
        self.seen_results = {}
        self.completed_task_ids = set()

        self._configure_style()
        self._build_layout()
        self.root.protocol("WM_DELETE_WINDOW", self.exit_app)
        self.root.after(100, self._poll_events)

    def _configure_style(self):
        style = ttk.Style(self.root)
        try:
            style.theme_use("clam")
        except tk.TclError:
            pass

        style.configure(
            ".",
            background=COLORS["background"],
            foreground=COLORS["text"],
            font=("Segoe UI", 10),
        )
        style.configure("Panel.TFrame", background=COLORS["panel"])
        style.configure("PanelAlt.TFrame", background=COLORS["panel_alt"])
        style.configure(
            "Title.TLabel",
            background=COLORS["background"],
            foreground=COLORS["text"],
            font=("Segoe UI", 21, "bold"),
        )
        style.configure(
            "Subtitle.TLabel",
            background=COLORS["background"],
            foreground=COLORS["muted"],
            font=("Segoe UI", 10),
        )
        style.configure(
            "CardTitle.TLabel",
            background=COLORS["panel"],
            foreground=COLORS["muted"],
            font=("Segoe UI", 9, "bold"),
        )
        style.configure(
            "CardValue.TLabel",
            background=COLORS["panel"],
            foreground=COLORS["text"],
            font=("Segoe UI", 19, "bold"),
        )
        style.configure(
            "Section.TLabel",
            background=COLORS["panel"],
            foreground=COLORS["text"],
            font=("Segoe UI", 12, "bold"),
        )
        style.configure(
            "Detail.TLabel",
            background=COLORS["panel_alt"],
            foreground=COLORS["text"],
            font=("Segoe UI", 10),
        )
        style.configure(
            "Muted.TLabel",
            background=COLORS["panel_alt"],
            foreground=COLORS["muted"],
            font=("Segoe UI", 9),
        )
        style.configure(
            "Accent.TButton",
            background=COLORS["accent"],
            foreground="#07111d",
            font=("Segoe UI", 10, "bold"),
            padding=(16, 9),
            borderwidth=0,
        )
        style.map("Accent.TButton", background=[("disabled", "#38556a")])
        style.configure(
            "Secondary.TButton",
            background=COLORS["panel_alt"],
            foreground=COLORS["text"],
            padding=(14, 8),
            borderwidth=0,
        )
        style.configure(
            "Danger.TButton",
            background="#592c3b",
            foreground=COLORS["text"],
            padding=(14, 8),
            borderwidth=0,
        )
        style.configure(
            "Treeview",
            background=COLORS["panel_alt"],
            fieldbackground=COLORS["panel_alt"],
            foreground=COLORS["text"],
            rowheight=27,
            borderwidth=0,
            font=("Segoe UI", 9),
        )
        style.configure(
            "Treeview.Heading",
            background=COLORS["panel"],
            foreground=COLORS["muted"],
            font=("Segoe UI", 9, "bold"),
            relief="flat",
        )
        style.map(
            "Treeview",
            background=[("selected", "#28435c")],
            foreground=[("selected", COLORS["text"])],
        )

    def _panel(self, parent, padding=14):
        return ttk.Frame(parent, style="Panel.TFrame", padding=padding)

    def _build_layout(self):
        self.root.columnconfigure(0, weight=1)
        self.root.rowconfigure(3, weight=1)

        header = ttk.Frame(self.root, padding=(20, 17, 20, 10))
        header.grid(row=0, column=0, sticky="ew")
        header.columnconfigure(0, weight=1)
        ttk.Label(
            header,
            text="ALANA OS – MINI OPERATING SYSTEM",
            style="Title.TLabel",
        ).grid(row=0, column=0, sticky="w")
        ttk.Label(
            header,
            text="Process control  ·  shared queue  ·  worker synchronization",
            style="Subtitle.TLabel",
        ).grid(row=1, column=0, sticky="w", pady=(3, 0))

        metrics = ttk.Frame(self.root, padding=(20, 0, 20, 12))
        metrics.grid(row=1, column=0, sticky="ew")
        for column in range(5):
            metrics.columnconfigure(column, weight=1, uniform="metric")

        self.metric_values = {}
        metric_specs = [
            ("system", "SYSTEM STATUS", "IDLE"),
            ("tasks", "TOTAL TASKS", str(TASK_COUNT)),
            ("completed", "COMPLETED TASKS", "0"),
            ("processes", "WORKER PROCESSES", str(PROCESS_COUNT)),
            ("threads", "WORKER THREADS", str(THREAD_COUNT)),
        ]
        for column, (key, label, value) in enumerate(metric_specs):
            card = self._panel(metrics, padding=(14, 12))
            card.grid(row=0, column=column, sticky="ew", padx=(0 if column == 0 else 7, 0))
            ttk.Label(card, text=label, style="CardTitle.TLabel").pack(anchor="w")
            value_label = ttk.Label(card, text=value, style="CardValue.TLabel")
            value_label.pack(anchor="w", pady=(7, 0))
            self.metric_values[key] = value_label

        body = ttk.Frame(self.root, padding=(20, 0, 20, 12))
        body.grid(row=2, column=0, sticky="nsew")
        body.columnconfigure(0, weight=2, uniform="body")
        body.columnconfigure(1, weight=3, uniform="body")
        body.rowconfigure(0, weight=1)

        self._build_monitors(body)
        self._build_task_table(body)
        self._build_logs()

    def _build_monitors(self, parent):
        monitor = self._panel(parent)
        monitor.grid(row=0, column=0, sticky="nsew", padx=(0, 8))
        monitor.columnconfigure(0, weight=1)
        ttk.Label(monitor, text="Process Monitor", style="Section.TLabel").grid(
            row=0, column=0, sticky="w"
        )

        process_grid = ttk.Frame(monitor, style="Panel.TFrame")
        process_grid.grid(row=1, column=0, sticky="ew", pady=(10, 14))
        for column in range(PROCESS_COUNT):
            process_grid.columnconfigure(column, weight=1, uniform="process")
        self.process_cards = {}
        for worker_id in range(1, PROCESS_COUNT + 1):
            card = ttk.Frame(
                process_grid,
                style="PanelAlt.TFrame",
                padding=(11, 9),
            )
            card.grid(
                row=0,
                column=worker_id - 1,
                sticky="ew",
                padx=(0 if worker_id == 1 else 5, 0),
            )
            ttk.Label(
                card,
                text=f"WORKER PROCESS {worker_id}",
                style="Muted.TLabel",
            ).pack(anchor="w")
            status = ttk.Label(card, text="NOT STARTED", style="Detail.TLabel")
            status.pack(anchor="w", pady=(5, 2))
            pid = ttk.Label(card, text="PID: —  ·  PPID: —", style="Muted.TLabel")
            pid.pack(anchor="w")
            self.process_cards[worker_id] = {
                "status": status,
                "pid": pid,
                "pid_value": None,
            }

        ttk.Label(monitor, text="Worker Threads", style="Section.TLabel").grid(
            row=2, column=0, sticky="w", pady=(0, 8)
        )
        thread_grid = ttk.Frame(monitor, style="Panel.TFrame")
        thread_grid.grid(row=3, column=0, sticky="ew")
        for column in range(3):
            thread_grid.columnconfigure(column, weight=1, uniform="thread")
        self.thread_cards = {}
        for thread_id in range(1, THREAD_COUNT + 1):
            card = ttk.Frame(
                thread_grid,
                style="PanelAlt.TFrame",
                padding=(9, 8),
            )
            card.grid(
                row=(thread_id - 1) // 3,
                column=(thread_id - 1) % 3,
                sticky="ew",
                padx=4,
                pady=4,
            )
            ttk.Label(
                card,
                text=f"THREAD {thread_id}",
                style="Muted.TLabel",
            ).pack(anchor="w")
            status = ttk.Label(card, text="—", style="Detail.TLabel")
            status.pack(anchor="w", pady=(4, 1))
            process = ttk.Label(card, text="Process: —", style="Muted.TLabel")
            process.pack(anchor="w")
            self.thread_cards[thread_id] = {
                "status": status,
                "process": process,
                "pid": None,
            }

    def _build_task_table(self, parent):
        panel = self._panel(parent)
        panel.grid(row=0, column=1, sticky="nsew", padx=(8, 0))
        panel.columnconfigure(0, weight=1)
        panel.rowconfigure(1, weight=1)
        ttk.Label(panel, text="Shared Task Queue", style="Section.TLabel").grid(
            row=0, column=0, sticky="w", pady=(0, 10)
        )

        table_frame = ttk.Frame(panel, style="Panel.TFrame")
        table_frame.grid(row=1, column=0, sticky="nsew")
        table_frame.columnconfigure(0, weight=1)
        table_frame.rowconfigure(0, weight=1)
        columns = ("task", "type", "status", "worker", "result")
        self.task_table = ttk.Treeview(
            table_frame,
            columns=columns,
            show="headings",
            height=8,
        )
        headings = {
            "task": ("TASK ID", 65),
            "type": ("TASK TYPE", 140),
            "status": ("STATUS", 110),
            "worker": ("ASSIGNED WORKER", 180),
            "result": ("RESULT", 145),
        }
        for column, (heading, width) in headings.items():
            self.task_table.heading(column, text=heading)
            self.task_table.column(column, width=width, minwidth=55, anchor="w")
        self.task_table.tag_configure("queued", foreground=COLORS["yellow"])
        self.task_table.tag_configure("processing", foreground=COLORS["accent"])
        self.task_table.tag_configure("completed", foreground=COLORS["green"])
        self.task_table.tag_configure("failed", foreground=COLORS["red"])
        self.task_table.grid(row=0, column=0, sticky="nsew")
        scrollbar = ttk.Scrollbar(
            table_frame,
            orient="vertical",
            command=self.task_table.yview,
        )
        scrollbar.grid(row=0, column=1, sticky="ns")
        self.task_table.configure(yscrollcommand=scrollbar.set)
        self._reset_tasks()

    def _build_logs(self):
        panel = self._panel(self.root)
        panel.grid(row=3, column=0, sticky="nsew", padx=20, pady=(0, 12))
        panel.columnconfigure(0, weight=1)
        panel.rowconfigure(1, weight=1)
        log_header = ttk.Frame(panel, style="Panel.TFrame")
        log_header.grid(row=0, column=0, sticky="ew", pady=(0, 8))
        log_header.columnconfigure(1, weight=1)
        ttk.Label(log_header, text="Execution Logs", style="Section.TLabel").grid(
            row=0, column=0, sticky="w"
        )
        ttk.Label(
            log_header,
            text="Live output from GCC and the AlanaOS process",
            style="Muted.TLabel",
        ).grid(row=0, column=1, sticky="e", padx=(0, 12))
        self.run_button = ttk.Button(
            log_header,
            text="RUN ALANA OS",
            style="Accent.TButton",
            command=self.run_alana_os,
        )
        self.run_button.grid(row=0, column=2, padx=(0, 7))
        ttk.Button(
            log_header,
            text="CLEAR LOGS",
            style="Secondary.TButton",
            command=self.clear_logs,
        ).grid(row=0, column=3, padx=(0, 7))
        ttk.Button(
            log_header,
            text="EXIT",
            style="Danger.TButton",
            command=self.exit_app,
        ).grid(row=0, column=4)

        log_frame = ttk.Frame(panel, style="PanelAlt.TFrame")
        log_frame.grid(row=1, column=0, sticky="nsew")
        log_frame.columnconfigure(0, weight=1)
        log_frame.rowconfigure(0, weight=1)
        self.log_text = tk.Text(
            log_frame,
            height=4,
            wrap="none",
            background="#08101c",
            foreground="#c9d6e8",
            insertbackground=COLORS["text"],
            selectbackground="#28435c",
            relief="flat",
            borderwidth=0,
            padx=12,
            pady=10,
            font=("Consolas", 9),
            state="disabled",
        )
        self.log_text.grid(row=0, column=0, sticky="nsew")
        log_scroll = ttk.Scrollbar(log_frame, orient="vertical", command=self.log_text.yview)
        log_scroll.grid(row=0, column=1, sticky="ns")
        self.log_text.configure(yscrollcommand=log_scroll.set)

    def _reset_tasks(self):
        if not hasattr(self, "task_table"):
            return
        for row in self.task_table.get_children():
            self.task_table.delete(row)
        self.task_items = {}
        for task_id in range(1, TASK_COUNT + 1):
            item = self.task_table.insert(
                "",
                "end",
                values=(task_id, "Square", "NOT STARTED", "—", "—"),
            )
            self.task_items[task_id] = item

    def _reset_dashboard(self):
        self.completed_task_ids.clear()
        self.seen_results.clear()
        self.process_by_pid.clear()
        self.active_task_by_thread.clear()
        self.finished_threads.clear()
        self.metric_values["completed"].configure(text="0")
        for worker_id, card in self.process_cards.items():
            card["status"].configure(text="NOT STARTED", foreground=COLORS["muted"])
            card["pid"].configure(text="PID: —  ·  PPID: —")
            card["pid_value"] = None
        for thread_id, card in self.thread_cards.items():
            card["status"].configure(text="—", foreground=COLORS["muted"])
            card["process"].configure(text="Process: —")
            card["pid"] = None
        self._reset_tasks()

    def _append_log(self, line):
        self.log_text.configure(state="normal")
        self.log_text.insert("end", line + "\n")
        self.log_text.see("end")
        self.log_text.configure(state="disabled")

    def clear_logs(self):
        self.log_text.configure(state="normal")
        self.log_text.delete("1.0", "end")
        self.log_text.configure(state="disabled")

    def _set_system_status(self, status):
        colors = {
            "IDLE": COLORS["muted"],
            "RUNNING": COLORS["yellow"],
            "COMPLETED": COLORS["green"],
            "FAILED": COLORS["red"],
        }
        self.metric_values["system"].configure(
            text=status,
            foreground=colors.get(status, COLORS["text"]),
        )

    def _update_task(self, task_id, status=None, worker=None, result=None):
        item = self.task_items.get(task_id)
        if item is None:
            return
        current = list(self.task_table.item(item, "values"))
        if status is not None:
            current[2] = status
        if worker is not None:
            current[3] = worker
        if result is not None:
            current[4] = result
        tag = ""
        if current[2] == "QUEUED":
            tag = "queued"
        elif current[2] == "PROCESSING":
            tag = "processing"
        elif current[2] == "COMPLETED":
            tag = "completed"
        elif current[2].startswith("FAILED") or current[2] == "MISSING":
            tag = "failed"
        self.task_table.item(item, values=current, tags=(tag,) if tag else ())

    def _process_for_pid(self, pid):
        return self.process_by_pid.get(pid)

    def _update_process(self, worker_id, pid=None, ppid=None, status=None):
        card = self.process_cards.get(worker_id)
        if card is None:
            return
        if pid is not None:
            card["pid_value"] = pid
            self.process_by_pid[pid] = worker_id
            for thread_card in self.thread_cards.values():
                if thread_card["pid"] == pid:
                    thread_card["process"].configure(
                        text=f"Process {worker_id} · PID {pid}"
                    )
        if status is not None:
            card["status"].configure(
                text=status,
                foreground=(COLORS["green"] if status == "COMPLETED" else
                            COLORS["red"] if status in ("FAILED", "TERMINATED") else
                            COLORS["yellow"] if status == "RUNNING" else COLORS["muted"]),
            )
        shown_pid = card["pid_value"] if card["pid_value"] is not None else "—"
        shown_ppid = ppid if ppid is not None else "—"
        card["pid"].configure(text=f"PID: {shown_pid}  ·  PPID: {shown_ppid}")

    def _update_thread(self, thread_id, status, pid=None):
        card = self.thread_cards.get(thread_id)
        if card is None:
            return
        if pid is not None:
            card["pid"] = pid
        card["status"].configure(
            text=status,
            foreground=(COLORS["green"] if status == "COMPLETED" else
                        COLORS["accent"] if status == "PROCESSING" else
                        COLORS["muted"] if status in ("STARTED", "—") else
                        COLORS["red"]),
        )
        worker_id = self._process_for_pid(card["pid"]) if card["pid"] else None
        process_text = f"Process {worker_id}" if worker_id else "Process: —"
        if worker_id and card["pid"]:
            process_text = f"Process {worker_id} · PID {card['pid']}"
        card["process"].configure(text=process_text)

    def _parse_output(self, line):
        match = re.search(
            r"\[Main\] Worker process (\d+) started: PID (\d+), PPID (\d+)\.",
            line,
        )
        if match:
            worker_id, pid, ppid = map(int, match.groups())
            self._update_process(worker_id, pid, ppid, "RUNNING")
            return

        match = re.search(
            r"\[Worker process (\d+)\] PID (\d+), PPID (\d+);",
            line,
        )
        if match:
            worker_id, pid, ppid = map(int, match.groups())
            self._update_process(worker_id, pid, ppid, "RUNNING")
            return

        match = re.search(r"\[Worker thread (\d+) \| PID (\d+)\] Started\.", line)
        if match:
            thread_id, pid = map(int, match.groups())
            self._update_thread(thread_id, "STARTED", pid)
            return

        match = re.search(
            r"\[Worker thread (\d+) \| PID (\d+)\] Processing task (\d+)\.",
            line,
        )
        if match:
            thread_id, pid, task_id = map(int, match.groups())
            self.active_task_by_thread[thread_id] = task_id
            worker_id = self._process_for_pid(pid)
            worker_text = f"Process {worker_id} · PID {pid} · Thread {thread_id}"
            self._update_task(task_id, "PROCESSING", worker=worker_text)
            self._update_thread(thread_id, "PROCESSING", pid)
            return

        match = re.search(r"\[Worker thread (\d+) \| PID (\d+)\] Exiting\.", line)
        if match:
            thread_id, pid = map(int, match.groups())
            self.finished_threads.add(thread_id)
            self._update_thread(thread_id, "COMPLETED", pid)
            return

        match = re.search(
            r"\[Main\] Submitted task (\d+) \(([^)]+)\)\.",
            line,
        )
        if match:
            task_id = int(match.group(1))
            task_type = match.group(2)
            item = self.task_items.get(task_id)
            if item:
                self.task_table.set(item, "type", task_type)
            self._update_task(task_id, "QUEUED")
            return

        match = re.search(
            r"\[Result\] Task (\d+) \| Worker PID (\d+) \| Thread (\d+) \| "
            r"Result (-?\d+) \| (COMPLETED|FAILED)",
            line,
        )
        if match:
            task_id, pid, thread_id = map(int, match.groups()[:3])
            result = match.group(4)
            status = match.group(5)
            self.seen_results[task_id] = self.seen_results.get(task_id, 0) + 1
            worker_id = self._process_for_pid(pid)
            worker_text = f"Process {worker_id} · PID {pid} · Thread {thread_id}"
            if self.seen_results[task_id] > 1:
                status = "FAILED (DUPLICATE)"
            self._update_task(task_id, status, worker_text, result)
            if status == "COMPLETED":
                self.completed_task_ids.add(task_id)
                self.metric_values["completed"].configure(
                    text=str(len(self.completed_task_ids))
                )
            return

        match = re.search(
            r"^Worker (\d+): PID (\d+) \| PPID (\d+) \| Status ([A-Z]+) "
            r"\| Exit code (-?\d+) \| Signal (\d+) \| Collected (YES|NO)$",
            line,
        )
        if match:
            worker_id = int(match.group(1))
            pid, ppid = int(match.group(2)), int(match.group(3))
            status = match.group(4)
            self._update_process(worker_id, pid, ppid, status)
            return

        match = re.search(r"Tasks completed: (\d+)", line)
        if match:
            self.metric_values["completed"].configure(text=match.group(1))
            return

        match = re.search(r"Overall system status: (PASSED|FAILED)", line)
        if match:
            self._set_system_status(
                "COMPLETED" if match.group(1) == "PASSED" else "FAILED"
            )

    def _poll_events(self):
        if self.closing:
            return
        try:
            while True:
                event, value = self.events.get_nowait()
                if event == "output":
                    line = value.rstrip("\r\n")
                    self._append_log(line)
                    self._parse_output(line)
                elif event == "done":
                    return_code, phase = value
                    self.running = False
                    self.run_button.configure(state="normal")
                    if return_code == 0 and phase == "execution":
                        if self.metric_values["system"].cget("text") != "FAILED":
                            self._set_system_status("COMPLETED")
                    else:
                        self._set_system_status("FAILED")
                    if phase == "compilation" and return_code != 0:
                        self._append_log("[GUI] Compilation failed; see compiler output above.")
                    elif phase == "execution" and return_code != 0:
                        self._append_log(
                            f"[GUI] AlanaOS exited with status {return_code}."
                        )
                elif event == "error":
                    self._append_log(f"[GUI] {value}")
                    self._set_system_status("FAILED")
                    self.running = False
                    self.run_button.configure(state="normal")
        except queue.Empty:
            pass
        self.root.after(100, self._poll_events)

    def _wsl_command(self, command_args):
        distro = os.environ.get("ALANAOS_WSL_DISTRO", "Ubuntu")
        windows_root = self.project_root
        drive = windows_root.drive.rstrip(":").lower()
        path_tail = windows_root.as_posix()[2:].lstrip("/")
        linux_root = f"/mnt/{drive}/{path_tail}"

        if command_args == COMPILE_ARGS:
            command = (
                f"cd {shlex.quote(linux_root)} && "
                f"{shlex.join(COMPILE_ARGS)}"
            )
            return ["wsl.exe", "-d", distro, "--", "bash", "-lc", command]
        return ["wsl.exe", "-d", distro, "--", "bash", "-lc", f"exec {OUTPUT_PATH}"]

    def _platform_command(self, command_args):
        if os.name == "nt":
            return self._wsl_command(command_args)
        return command_args

    def _set_active_process(self, process):
        with self.process_lock:
            self.active_process = process

    def _stream_process(self, process):
        with process.stdout:
            for line in process.stdout:
                self.events.put(("output", line))
        return process.wait()

    def _execute_pipeline(self):
        phase = "compilation"
        try:
            compile_display = " ".join(COMPILE_ARGS)
            self.events.put(("output", f"[GUI] Compiling: {compile_display}\n"))
            compile_process = subprocess.Popen(
                self._platform_command(COMPILE_ARGS),
                cwd=str(self.project_root) if os.name != "nt" else None,
                stdin=subprocess.DEVNULL,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
                encoding="utf-8",
                errors="replace",
                bufsize=1,
            )
            self._set_active_process(compile_process)
            compile_status = self._stream_process(compile_process)
            self._set_active_process(None)
            if compile_status != 0:
                self.events.put(("done", (compile_status, "compilation")))
                return

            self.events.put(("output", "[GUI] Compilation succeeded; launching AlanaOS.\n"))
            phase = "execution"
            run_process = subprocess.Popen(
                self._platform_command([OUTPUT_PATH]),
                cwd=str(self.project_root) if os.name != "nt" else None,
                stdin=subprocess.DEVNULL,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
                encoding="utf-8",
                errors="replace",
                bufsize=1,
            )
            self._set_active_process(run_process)
            run_status = self._stream_process(run_process)
            self._set_active_process(None)
            self.events.put(("done", (run_status, phase)))
        except Exception as error:
            self._set_active_process(None)
            self.events.put(("error", f"Could not start AlanaOS: {error}"))

    def run_alana_os(self):
        if self.running:
            return
        self.running = True
        self.run_button.configure(state="disabled")
        self._set_system_status("RUNNING")
        self._reset_dashboard()
        self.clear_logs()
        threading.Thread(target=self._execute_pipeline, daemon=True).start()

    def exit_app(self):
        if self.closing:
            return
        self.closing = True
        with self.process_lock:
            process = self.active_process
        if process is not None and process.poll() is None:
            try:
                process.terminate()
            except OSError:
                pass
        self.root.destroy()


def main():
    root = tk.Tk()
    AlanaOSDashboard(root)
    root.mainloop()


if __name__ == "__main__":
    main()
