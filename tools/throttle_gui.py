"""ESC throttle + height window for firmware/slider_esc_test.
Run:  python tools/throttle_gui.py [COM3]
Keys: H = hover, SPACE or Esc = STOP, Up/Down = +/-10 us, Right/Left = +/-50 us.
Close the Arduino IDE Serial Monitor first (only one program can use the port)."""
import sys, time, threading, queue, tkinter as tk
import serial

PORT = sys.argv[1] if len(sys.argv) > 1 else "COM3"
MIN_US, MAX_US = 1000, 1600          # sketch also caps at 1600
RAMP_US_PER_TICK = 10                # hover ramp: 10 us every 50 ms = 200 us/s (1000 -> 1500 in 2.5 s)
SPAN = 30.0                          # seconds shown on the plots

class App:
    def __init__(self, root):
        self.root = root
        root.title(f"ESC throttle - {PORT}")
        self.q = queue.Queue()
        self.sent = self.target = MIN_US
        self.ser = None
        self.height = None

        top = tk.Frame(root); top.pack(pady=(10, 0))
        big = ("Segoe UI", 26, "bold")
        self.val = tk.Label(top, text="1000 us", font=big, width=8); self.val.pack(side="left", padx=16)
        self.hlab = tk.Label(top, text="-- cm", font=big, width=8, fg="#2e7d32"); self.hlab.pack(side="left", padx=16)
        self.pct = tk.Label(root, text="0 % of full throttle", font=("Segoe UI", 11)); self.pct.pack()

        self.scale = tk.Scale(root, from_=MIN_US, to=MAX_US, orient="horizontal", length=520,
                              resolution=5, showvalue=False)
        self.scale.pack(padx=12, pady=8)
        for ev in ("<B1-Motion>", "<ButtonRelease-1>"):           # only your mouse moves the motor
            self.scale.bind(ev, lambda e: self.set(int(self.scale.get())))

        row = tk.Frame(root); row.pack()
        for d in (-50, -10, +10, +50):
            tk.Button(row, text=f"{d:+d}", width=6, font=("Segoe UI", 12),
                      command=lambda d=d: self.nudge(d)).pack(side="left", padx=3)
        row2 = tk.Frame(root); row2.pack(pady=4)
        for v in (1100, 1200, 1300, 1400):
            tk.Button(row2, text=str(v), width=6, command=lambda v=v: self.set(v)).pack(side="left", padx=3)

        btns = tk.Frame(root); btns.pack(fill="x", padx=12, pady=8)
        hov = tk.Frame(btns); hov.pack(side="left", fill="both", expand=True, padx=(0, 6))
        tk.Button(hov, text="HOVER  (H)", bg="#2e7d32", fg="white", activebackground="#1b5e20",
                  font=("Segoe UI", 18, "bold"), height=2, command=self.hover).pack(fill="x")
        hrow = tk.Frame(hov); hrow.pack(pady=(4, 0))
        tk.Label(hrow, text="hover throttle").pack(side="left")
        self.hover_us = tk.Spinbox(hrow, from_=1300, to=MAX_US, increment=10, width=6, justify="center")
        self.hover_us.delete(0, "end"); self.hover_us.insert(0, "1500"); self.hover_us.pack(side="left", padx=4)
        tk.Button(btns, text="STOP  (space)", bg="#c62828", fg="white", activebackground="#8e0000",
                  font=("Segoe UI", 18, "bold"), height=2, command=self.stop).pack(side="left", fill="both", expand=True)

        # plots: throttle (blue) and ultrasonic height (green), last 30 s, numbers only
        self.W, self.H = 520, 150
        self.tplot = tk.Canvas(root, width=self.W, height=self.H, bg="white", highlightthickness=0)
        self.tplot.pack(padx=12, pady=(0, 6))
        self.hplot = tk.Canvas(root, width=self.W, height=self.H, bg="white", highlightthickness=0)
        self.hplot.pack(padx=12, pady=(0, 8))
        self.t0 = time.time()
        self.thist = []       # (t, throttle us)
        self.hhist = []       # (t, height cm)

        self.log = tk.Text(root, height=5, width=60, font=("Consolas", 10), state="disabled")
        self.log.pack(padx=12, pady=(0, 10))
        self.log.tag_config("err", foreground="#c62828"); self.log.tag_config("info", foreground="#1565c0")

        for k in ("<space>", "<Escape>"): root.bind(k, lambda e: self.stop())
        root.bind("<h>", lambda e: self.hover()); root.bind("<H>", lambda e: self.hover())
        root.bind("<Up>", lambda e: self.nudge(10)); root.bind("<Down>", lambda e: self.nudge(-10))
        root.bind("<Right>", lambda e: self.nudge(50)); root.bind("<Left>", lambda e: self.nudge(-50))
        root.protocol("WM_DELETE_WINDOW", self.close)

        threading.Thread(target=self.reader, daemon=True).start()
        self.tick()

    # --- serial ---
    def reader(self):
        try:
            self.ser = serial.Serial(PORT, 9600, timeout=0.2)   # opening resets the Uno (ESC sees 1000)
            self.q.put(("info", f"connected to {PORT}"))
        except Exception as e:
            self.q.put(("err", f"cannot open {PORT}: {e}\nClose the Arduino IDE Serial Monitor and restart this.")); return
        while self.ser:
            try:
                line = self.ser.readline().decode(errors="replace").strip()
            except Exception as e:
                self.q.put(("err", f"serial lost: {e}")); return
            if line: self.q.put(("board", line))

    def write(self, us):
        us = max(MIN_US, min(MAX_US, us))
        self.sent = us
        self.val.config(text=f"{us} us")
        self.pct.config(text=f"{(us - MIN_US) * 100 // (2000 - MIN_US)} % of full throttle")
        if self.scale.get() != us: self.scale.set(us)
        if self.ser:
            try: self.ser.write(f"{us}\n".encode())
            except Exception as e: self.q.put(("err", str(e)))

    # manual commands act immediately and cancel any hover ramp
    def set(self, us):
        us = max(MIN_US, min(MAX_US, us))
        if us == self.sent and us == self.target: return
        self.target = us; self.write(us)
    def nudge(self, d): self.set(self.sent + d)
    def stop(self):
        self.target = MIN_US; self.write(MIN_US); self.add("STOP", "info")
    def hover(self):
        try: us = int(self.hover_us.get())
        except ValueError: us = 1500
        self.target = max(MIN_US, min(MAX_US, us))
        self.add(f"HOVER: ramping to {self.target} us", "info")

    # --- ui ---
    def add(self, text, kind):
        self.log.config(state="normal")
        self.log.insert("end", f"{time.strftime('%H:%M:%S')}  {text}\n", kind)
        self.log.see("end"); self.log.config(state="disabled")

    def tick(self):
        now = time.time() - self.t0
        while not self.q.empty():
            kind, text = self.q.get()
            if kind == "board":
                if text.startswith("d "):
                    try: cm = float(text[2:])
                    except ValueError: continue
                    if cm > 0:                                   # 0 = no echo
                        self.height = cm; self.hhist.append((now, cm))
                        self.hlab.config(text=f"{cm:.1f} cm")
                    continue
                if text.isdigit() and int(text) == self.target:   # quiet during ramps
                    self.add(f"board at {text} us", "board")
                continue
            self.add(text, kind)

        if self.sent != self.target:                             # hover ramp
            step = max(-RAMP_US_PER_TICK, min(RAMP_US_PER_TICK, self.target - self.sent))
            self.write(self.sent + step)

        self.shown = getattr(self, "shown", self.sent)
        self.shown += (self.sent - self.shown) * 0.35
        self.thist.append((now, self.shown))
        cut = now - SPAN
        self.thist = [p for p in self.thist if p[0] >= cut]
        self.hhist = [p for p in self.hhist if p[0] >= cut]
        self.draw(self.tplot, self.thist, now, MIN_US, MAX_US, 100, "#1565c0", "#e3edf9")
        hmax = max([30.0] + [h for _, h in self.hhist])
        hmax = (int(hmax) // 10 + 1) * 10
        self.draw(self.hplot, self.hhist, now, 0, hmax, max(5, hmax // 6 // 5 * 5), "#2e7d32", "#e5f3e6")
        self.root.after(50, self.tick)

    def draw(self, c, hist, now, lo, hi, grid, line, fill):
        W, H = self.W, self.H
        L, R, T, B = 40, W - 8, 10, H - 10
        x = lambda t: L + (t - (now - SPAN)) / SPAN * (R - L)
        y = lambda v: B - (v - lo) / (hi - lo) * (B - T)
        c.delete("all")
        for v in range(int(lo), int(hi) + 1, int(grid)):         # guide lines + numbers only
            c.create_line(L, y(v), R, y(v), fill="#f0f0f0")
            c.create_text(L - 6, y(v), text=str(v), anchor="e", font=("Segoe UI", 8), fill="#888")
        pts = []
        for t, v in hist: pts += [x(t), y(v)]
        if len(pts) >= 4:
            c.create_polygon(pts[0], B, *pts, pts[-2], B, fill=fill, outline="", smooth=True)
            c.create_line(*pts, fill=line, width=2.5, smooth=True, splinesteps=4,
                          capstyle="round", joinstyle="round")

    def close(self):
        if self.ser:
            try: self.ser.write(b"1000\n"); time.sleep(0.2); self.ser.close()
            except Exception: pass
            self.ser = None
        self.root.destroy()

if __name__ == "__main__":
    root = tk.Tk(); App(root); root.mainloop()
