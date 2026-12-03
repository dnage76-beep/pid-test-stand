"""Derek's flight monitor for firmware/radio_flight.
Shows the link, what Adam is sending, what the ESC actually gets, height, IMU,
live plots and an event log. Big KILL button (or SPACE) sends 's' to the flight Uno.
Every line is logged to data/YYYY-MM-DD_HHMMSS_flight.csv.

Run:  python tools/flight_monitor.py [COM3]
Close the Arduino IDE Serial Monitor first (only one program can use the port).
"""
import sys, os, time, threading, queue, datetime, collections
import tkinter as tk
import serial
import matplotlib
matplotlib.use("TkAgg")
from matplotlib.figure import Figure
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg

PORT = sys.argv[1] if len(sys.argv) > 1 else "COM3"
SPAN = 30.0
COLS = ["ms", "throttle_us", "height_cm", "accZ_g", "gyroX", "gyroY", "gyroZ",
        "link", "latched", "killed", "adam_us", "cmd_hz"]
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

GREEN, RED, AMBER, GREY = "#2e7d32", "#c62828", "#ef8f00", "#616161"


class App:
    def __init__(self, root):
        self.root = root
        root.title(f"FLIGHT MONITOR - {PORT}   (SPACE = KILL)")
        root.configure(bg="#111")
        self.q = queue.Queue()
        self.ser = None
        self.last = None
        self.t = collections.deque(); self.esc = collections.deque()
        self.adam = collections.deque(); self.h = collections.deque()
        os.makedirs(os.path.join(ROOT, "data"), exist_ok=True)
        stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H%M%S")
        self.logpath = os.path.join(ROOT, "data", f"{stamp}_flight.csv")
        self.log = open(self.logpath, "w", buffering=1)
        self.log.write("pc_time," + ",".join(COLS) + "\n")

        f = ("Segoe UI", 12); fb = ("Segoe UI", 13, "bold")
        # status row
        top = tk.Frame(root, bg="#111"); top.pack(fill="x", padx=10, pady=(10, 4))
        self.linkL = tk.Label(top, text="NO DATA", font=("Segoe UI", 20, "bold"), fg="white", bg=GREY, width=12)
        self.linkL.pack(side="left", padx=4)
        self.stateL = tk.Label(top, text="--", font=("Segoe UI", 20, "bold"), fg="white", bg=GREY, width=16)
        self.stateL.pack(side="left", padx=4)
        self.rateL = tk.Label(top, text="0 cmds/s from Adam", font=fb, fg="#ddd", bg="#111")
        self.rateL.pack(side="left", padx=12)
        tk.Button(top, text="GO (release kill)", font=fb, command=lambda: self.send("go"), width=16).pack(side="right", padx=4)
        tk.Button(top, text="KILL", font=("Segoe UI", 20, "bold"), fg="white", bg=RED, activebackground="#8e0000",
                  command=lambda: self.send("s"), width=8).pack(side="right", padx=4)

        # big numbers
        mid = tk.Frame(root, bg="#111"); mid.pack(fill="x", padx=10, pady=4)
        self.big = {}
        for key, title, color in [("adam", "ADAM IS SENDING", "#4fc3f7"), ("esc", "ESC IS GETTING", "#ffb74d"),
                                  ("h", "HEIGHT", "#81c784"), ("imu", "accZ / gyro x,y,z", "#ce93d8")]:
            box = tk.Frame(mid, bg="#1e1e1e", padx=12, pady=6); box.pack(side="left", expand=True, fill="x", padx=4)
            tk.Label(box, text=title, font=f, fg="#aaa", bg="#1e1e1e").pack()
            lab = tk.Label(box, text="--", font=("Consolas", 26 if key != "imu" else 16, "bold"), fg=color, bg="#1e1e1e")
            lab.pack(); self.big[key] = lab

        # plots
        fig = Figure(figsize=(10, 4.2), dpi=96, facecolor="#111")
        self.ax1 = fig.add_subplot(211); self.ax2 = fig.add_subplot(212, sharex=self.ax1)
        for ax in (self.ax1, self.ax2):
            ax.set_facecolor("#1a1a1a"); ax.tick_params(colors="#bbb"); ax.grid(alpha=0.2)
            for s in ax.spines.values(): s.set_color("#444")
        self.lAdam, = self.ax1.plot([], [], color="#4fc3f7", lw=1.5, label="Adam sent")
        self.lEsc, = self.ax1.plot([], [], color="#ffb74d", lw=2, label="ESC gets")
        self.ax1.set_ylabel("throttle us", color="#bbb"); self.ax1.set_ylim(980, 1620)
        self.ax1.legend(loc="upper left", facecolor="#222", labelcolor="#ddd", fontsize=9)
        self.lH, = self.ax2.plot([], [], color="#81c784", lw=1.5)
        self.ax2.set_ylabel("height cm", color="#bbb"); self.ax2.set_xlabel("seconds", color="#bbb")
        fig.tight_layout()
        self.canvas = FigureCanvasTkAgg(fig, master=root)
        self.canvas.get_tk_widget().pack(fill="both", expand=True, padx=10)

        # event log
        tk.Label(root, text="Events (what Adam sent, link changes, kills)", font=f, fg="#aaa", bg="#111").pack(anchor="w", padx=12)
        self.events = tk.Listbox(root, height=8, font=("Consolas", 11), bg="#1e1e1e", fg="#eee")
        self.events.pack(fill="x", padx=10, pady=(0, 6))
        self.foot = tk.Label(root, text=f"Logging to {self.logpath}", font=("Segoe UI", 9), fg="#888", bg="#111")
        self.foot.pack(anchor="w", padx=12, pady=(0, 8))

        root.bind("<space>", lambda e: self.send("s"))
        root.protocol("WM_DELETE_WINDOW", self.close)
        threading.Thread(target=self.reader, daemon=True).start()
        self.root.after(100, self.tick)

    def event(self, text, color="#eee"):
        self.events.insert("end", f"{time.strftime('%H:%M:%S')}  {text}")
        self.events.itemconfig("end", fg=color)
        self.events.see("end")

    def reader(self):
        while True:
            try:
                self.ser = serial.Serial(PORT, 115200, timeout=0.2)
                self.q.put(("#", f"Connected to {PORT} (the flight Uno resets: motor starts latched off)"))
                buf = b""
                while True:
                    buf += self.ser.read(256)
                    while b"\n" in buf:
                        line, buf = buf.split(b"\n", 1)
                        self.q.put(("L", line.decode(errors="replace").strip()))
            except Exception as e:
                self.q.put(("#", f"Serial problem: {e}  (close the Arduino IDE Serial Monitor) - retrying"))
                self.ser = None
                time.sleep(2)

    def send(self, cmd):
        if self.ser:
            self.ser.write((cmd + "\n").encode())
            self.event(f"YOU sent '{cmd}'", RED if cmd == "s" else "#ffd54f")
        else:
            self.event("Not connected: could not send " + cmd, RED)

    def tick(self):
        while not self.q.empty():
            kind, line = self.q.get()
            if kind == "#":
                self.event(line, "#ffd54f"); continue
            if not line: continue
            if line.startswith("#"):
                c = "#4fc3f7" if "ADAM" in line else (RED if ("LOST" in line or "KILL" in line or "NOT" in line) else "#eee")
                self.event(line.lstrip("# "), c); continue
            parts = line.split(",")
            if len(parts) < 10 or not parts[0].isdigit(): continue
            self.log.write(f"{time.time():.3f},{line}\n")
            try:
                v = [float(x) for x in parts]
            except ValueError:
                continue
            self.last = v
            ts = v[0] / 1000.0
            self.t.append(ts); self.esc.append(v[1]); self.h.append(v[2] if v[2] >= 0 else float("nan"))
            self.adam.append(v[10] if len(v) > 10 and v[10] >= 0 else float("nan"))
            while self.t and self.t[-1] - self.t[0] > SPAN:
                self.t.popleft(); self.esc.popleft(); self.h.popleft(); self.adam.popleft()
        if self.last:
            v = self.last
            link, latched, killed = int(v[7]), int(v[8]), int(v[9])
            adam = int(v[10]) if len(v) > 10 else None
            hz = int(v[11]) if len(v) > 11 else None
            self.linkL.config(text="LINK UP" if link else "NO LINK", bg=GREEN if link else RED)
            if killed: self.stateL.config(text="KILLED (you)", bg=RED)
            elif latched: self.stateL.config(text="LATCHED OFF", bg=AMBER)
            elif v[1] > 1000: self.stateL.config(text="MOTOR RUNNING", bg="#1565c0")
            else: self.stateL.config(text="READY", bg=GREEN)
            self.rateL.config(text=f"{hz} cmds/s from Adam" if hz is not None else "", fg=GREEN if hz and hz >= 15 else RED)
            self.big["adam"].config(text="--" if adam is None or adam < 0 else f"{adam} us")
            self.big["esc"].config(text=f"{int(v[1])} us")
            self.big["h"].config(text="no echo" if v[2] < 0 else f"{v[2]:.1f} cm")
            self.big["imu"].config(text=f"{v[3]:.2f}g  {v[4]:.0f} {v[5]:.0f} {v[6]:.0f}")
            if self.t:
                t0 = self.t[-1] - SPAN
                xs = [x - t0 for x in self.t]
                self.lAdam.set_data(xs, list(self.adam)); self.lEsc.set_data(xs, list(self.esc)); self.lH.set_data(xs, list(self.h))
                self.ax1.set_xlim(0, SPAN)
                hs = [x for x in self.h if x == x]
                if hs: self.ax2.set_ylim(min(hs) - 2, max(hs) + 2)
                self.canvas.draw_idle()
        self.root.after(100, self.tick)

    def close(self):
        try:
            if self.ser: self.ser.close()
        finally:
            self.log.close(); self.root.destroy()


if __name__ == "__main__":
    root = tk.Tk(); root.geometry("1200x860")
    App(root); root.mainloop()
