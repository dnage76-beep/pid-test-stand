"""ESC throttle control window for firmware/slider_esc_test.
Run:  python tools/throttle_gui.py [COM3]
Keys: Up/Down = +/-10 us, Right/Left = +/-50 us, SPACE or Esc = STOP.
Close the Arduino IDE Serial Monitor first (only one program can use the port)."""
import sys, time, threading, queue, tkinter as tk
import serial

PORT = sys.argv[1] if len(sys.argv) > 1 else "COM3"
MIN_US, MAX_US = 1000, 1600          # sketch also caps at 1600

class App:
    def __init__(self, root):
        self.root = root
        root.title(f"ESC throttle - {PORT}")
        self.q = queue.Queue()
        self.sent = MIN_US
        self.last_echo = time.time()
        self.ser = None

        big = ("Segoe UI", 28, "bold")
        self.val = tk.Label(root, text="1000 us", font=big); self.val.pack(pady=(10, 0))
        self.pct = tk.Label(root, text="0 %  |  connecting...", font=("Segoe UI", 11)); self.pct.pack()

        self.scale = tk.Scale(root, from_=MIN_US, to=MAX_US, orient="horizontal", length=520,
                              resolution=5, showvalue=False, command=lambda v: self.send(int(float(v))))
        self.scale.pack(padx=12, pady=8)

        row = tk.Frame(root); row.pack()
        for d in (-50, -10, +10, +50):
            tk.Button(row, text=f"{d:+d}", width=6, font=("Segoe UI", 12),
                      command=lambda d=d: self.nudge(d)).pack(side="left", padx=3)
        row2 = tk.Frame(root); row2.pack(pady=4)
        for v in (1100, 1150, 1200, 1300):
            tk.Button(row2, text=str(v), width=6, command=lambda v=v: self.set(v)).pack(side="left", padx=3)

        tk.Button(root, text="STOP  (space)", bg="#c62828", fg="white", activebackground="#8e0000",
                  font=("Segoe UI", 20, "bold"), height=2, command=self.stop).pack(fill="x", padx=12, pady=8)

        # live plot: commanded throttle (line) and board-confirmed values (dots), last 30 s
        self.W, self.H, self.SPAN = 520, 180, 30.0
        self.plot = tk.Canvas(root, width=self.W, height=self.H, bg="white", highlightthickness=1,
                              highlightbackground="#bbb")
        self.plot.pack(padx=12, pady=(0, 8))
        self.t0 = time.time()
        self.hist = []        # (t, commanded us), sampled every 100 ms
        self.conf = []        # (t, board-confirmed us)
        self.sample()

        self.log = tk.Text(root, height=8, width=60, font=("Consolas", 10), state="disabled")
        self.log.pack(padx=12, pady=(0, 10))

        for k in ("<space>", "<Escape>"): root.bind(k, lambda e: self.stop())
        root.bind("<Up>", lambda e: self.nudge(10)); root.bind("<Down>", lambda e: self.nudge(-10))
        root.bind("<Right>", lambda e: self.nudge(50)); root.bind("<Left>", lambda e: self.nudge(-50))
        root.protocol("WM_DELETE_WINDOW", self.close)

        threading.Thread(target=self.reader, daemon=True).start()
        self.poll()

    # --- serial ---
    def reader(self):
        try:
            self.ser = serial.Serial(PORT, 9600, timeout=0.2)   # opening resets the Uno (ESC sees 1000)
            self.q.put(("info", f"connected to {PORT}, board resetting..."))
        except Exception as e:
            self.q.put(("err", f"cannot open {PORT}: {e}\nClose the Arduino IDE Serial Monitor and restart this.")); return
        while self.ser:
            try:
                line = self.ser.readline().decode(errors="replace").strip()
            except Exception as e:
                self.q.put(("err", f"serial lost: {e}")); return
            if line: self.q.put(("board", line))

    def send(self, us):
        us = max(MIN_US, min(MAX_US, us))
        self.sent = us
        self.val.config(text=f"{us} us")
        self.pct.config(text=f"{(us - MIN_US) * 100 // (2000 - MIN_US)} % of full throttle")
        if self.scale.get() != us: self.scale.set(us)
        if self.ser:
            try: self.ser.write(f"{us}\n".encode())
            except Exception as e: self.q.put(("err", str(e)))

    def set(self, us): self.send(us)
    def nudge(self, d): self.send(self.sent + d)
    def stop(self):
        self.send(MIN_US); self.add("STOP sent", "info")

    # --- ui ---
    def add(self, text, kind):
        self.log.config(state="normal")
        self.log.insert("end", f"{time.strftime('%H:%M:%S')}  {text}\n", kind)
        self.log.see("end"); self.log.config(state="disabled")

    def poll(self):
        self.log.tag_config("err", foreground="#c62828"); self.log.tag_config("info", foreground="#1565c0")
        while not self.q.empty():
            kind, text = self.q.get()
            if kind == "board":
                self.last_echo = time.time()
                if text.isdigit(): self.conf.append((time.time() - self.t0, int(text)))
                text = ("board ready - plug in battery, wait for beeps" if "Plug in battery" in text
                        else f"board confirmed {text} us")
            self.add(text, kind)
        self.root.after(50, self.poll)

    def sample(self):
        now = time.time() - self.t0
        self.hist.append((now, self.sent))
        cut = now - self.SPAN
        self.hist = [h for h in self.hist if h[0] >= cut]
        self.conf = [c for c in self.conf if c[0] >= cut]
        self.draw(now)
        self.root.after(100, self.sample)

    def draw(self, now):
        c, W, H = self.plot, self.W, self.H
        L, R, T, B = 44, W - 8, 8, H - 20                       # plot margins
        x = lambda t: L + (t - (now - self.SPAN)) / self.SPAN * (R - L)
        y = lambda us: B - (us - MIN_US) / (MAX_US - MIN_US) * (B - T)
        c.delete("all")
        for us in range(MIN_US, MAX_US + 1, 100):
            c.create_line(L, y(us), R, y(us), fill="#eee")
            c.create_text(L - 4, y(us), text=str(us), anchor="e", font=("Segoe UI", 8), fill="#666")
        for s_ago in (0, 10, 20, 30):
            c.create_text(x(now - s_ago), B + 10, text=f"-{s_ago}s" if s_ago else "now",
                          font=("Segoe UI", 8), fill="#666")
        c.create_rectangle(L, T, R, B, outline="#ccc")
        pts = []
        for i, (t, us) in enumerate(self.hist):                 # step line
            if i: pts += [x(t), y(self.hist[i - 1][1])]
            pts += [x(t), y(us)]
        if len(pts) >= 4: c.create_line(*pts, fill="#1565c0", width=2)
        for t, us in self.conf:
            c.create_oval(x(t) - 3, y(us) - 3, x(t) + 3, y(us) + 3, fill="#2e7d32", outline="")
        c.create_text(R - 4, T + 8, anchor="e", font=("Segoe UI", 8),
                      text="blue = commanded   green = board confirmed", fill="#444")

    def close(self):
        if self.ser:
            try: self.ser.write(b"1000\n"); time.sleep(0.2); self.ser.close()
            except Exception: pass
            self.ser = None
        self.root.destroy()

if __name__ == "__main__":
    root = tk.Tk(); App(root); root.mainloop()
