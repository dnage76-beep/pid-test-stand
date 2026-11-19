"""ESC throttle control window for firmware/slider_esc_test.
Run:  python tools/throttle_gui.py [COM3]
Keys: SPACE = start/stop toggle, Esc = STOP, Up/Down = +/-10 us, Right/Left = +/-50 us.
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
                              resolution=5, showvalue=False, command=lambda v: self.set(int(float(v))))
        self.scale.pack(padx=12, pady=8)

        row = tk.Frame(root); row.pack()
        for d in (-50, -10, +10, +50):
            tk.Button(row, text=f"{d:+d}", width=6, font=("Segoe UI", 12),
                      command=lambda d=d: self.nudge(d)).pack(side="left", padx=3)
        row2 = tk.Frame(root); row2.pack(pady=4)
        for v in (1100, 1150, 1200, 1300):
            tk.Button(row2, text=str(v), width=6, command=lambda v=v: self.set(v)).pack(side="left", padx=3)

        self.btn = tk.Button(root, font=("Segoe UI", 20, "bold"), height=2, fg="white", command=self.toggle)
        self.btn.pack(fill="x", padx=12, pady=8)

        self.log = tk.Text(root, height=8, width=60, font=("Consolas", 10), state="disabled")
        self.log.pack(padx=12, pady=(0, 10))

        root.bind("<space>", lambda e: self.toggle()); root.bind("<Escape>", lambda e: self.stop())
        self.running = False
        self.show_state(); root.after(300, lambda: self.set(1100))   # default target after slider settles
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

    def write(self, us):
        if self.ser:
            try: self.ser.write(f"{us}\n".encode())
            except Exception as e: self.q.put(("err", str(e)))

    def send(self, us):
        """Set the target throttle; only reaches the motor while running."""
        us = max(MIN_US, min(MAX_US, us))
        self.sent = us
        self.val.config(text=f"{us} us")
        self.pct.config(text=f"target {(us - MIN_US) * 100 // (2000 - MIN_US)} % of full throttle")
        if self.scale.get() != us: self.scale.set(us)
        if getattr(self, "running", False): self.write(us)

    def show_state(self):
        if not hasattr(self, "btn"): return
        if self.running:
            self.btn.config(text="STOP  (space)", bg="#c62828", activebackground="#8e0000")
        else:
            self.btn.config(text=f"START at {self.sent} us  (space)", bg="#2e7d32", activebackground="#1b5e20")

    def toggle(self):
        if self.running: self.stop()
        else:
            self.running = True; self.write(self.sent)
            self.add(f"START at {self.sent} us", "info"); self.show_state()

    def set(self, us): self.send(us); self.show_state()
    def nudge(self, d): self.send(self.sent + d); self.show_state()
    def stop(self):
        self.running = False; self.write(MIN_US)
        self.add("STOP sent (1000 us)", "info"); self.show_state()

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
                text = ("board ready - plug in battery, wait for beeps" if "Plug in battery" in text
                        else f"board confirmed {text} us")
            self.add(text, kind)
        self.root.after(50, self.poll)

    def close(self):
        if self.ser:
            try: self.ser.write(b"1000\n"); time.sleep(0.2); self.ser.close()
            except Exception: pass
            self.ser = None
        self.root.destroy()

if __name__ == "__main__":
    root = tk.Tk(); App(root); root.mainloop()
