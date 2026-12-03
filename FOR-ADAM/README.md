# FOR ADAM: ground station setup

You run the **ground station**: your laptop → USB → your Arduino with an nRF24L01+ on it. You type the throttle; the stand's height, accel and gyro come back to your screen.

## 1. Wire the radio to your Arduino (USB unplugged)

| nRF24L01+ | Arduino |
|---|---|
| VCC | **3.3V** (never 5V) |
| GND | GND |
| CE | D6 |
| CSN | D10 |
| SCK | D13 |
| MOSI | D11 |
| MISO | D12 |
| IRQ | nothing |

Put a 10–100 µF capacitor across the radio's VCC and GND, with the stripe (−) to GND, as close to the radio as you can. Use male-female jumpers, because the radio's header shorts if pushed into a breadboard. Nothing else goes on your board. The diagram is on Drive: "Arduino Uno Wiring Diagram.png".

## 2. Get the files

On https://github.com/dnage76-beep/pid-test-stand, click the green **Code** button, then **Download ZIP**. **Extract** the zip (right-click > Extract All on Windows; double-click on Mac). Don't run the installer from inside the zip.

## 3. Plug in your Arduino and double-click the installer

- **Windows:** open `FOR-ADAM`, double-click **`install-windows.bat`**. If a blue "Windows protected your PC" box appears, click **More info → Run anyway**.
- **Mac:** open `FOR-ADAM`, right-click **`install-mac.command` → Open → Open**. If it won't run, open Terminal, type `bash ` (with a space), drag the file in, and press Enter.

The installer:
1. downloads the Arduino tools (only for this project; your other Arduino stuff is untouched)
2. installs the board support and the **RF24** radio library
3. finds your Arduino (if you have two plugged in, it asks which one)
4. uploads the ground-station sketch
5. opens the sketch in your **Arduino IDE** (if you don't have the IDE, it offers to install it)
6. opens a monitor where you type commands

## 4. Use it

- Wait for `# LINK UP` (Derek's side has to be on).
- Type a throttle from **1000 to 1600** and press Enter. Start at `1050`.
- Type **`s`** and Enter to **STOP**.
- If the link drops for half a second, the motor stops by itself and stays stopped until you type a throttle again. Derek can also kill it from his side.

Only one program can talk to the Arduino at a time. To use the IDE's Serial Monitor instead (115200 baud, "Newline"), close the installer window first.

Columns: `ms, throttle_us, height_cm, accZ_g, gyroX, gyroY, gyroZ, latched, killed, link_pct`. `link_pct` should be 95–100.

## If something goes wrong

| You see | Fix |
|---|---|
| `nRF24 NOT FOUND` | Radio wiring: VCC on 3.3V, then CE D6, CSN D10, SCK D13, MOSI D11, MISO D12 |
| Never says `LINK UP` | Derek's board isn't on, or one radio is missing its capacitor |
| `link_pct` low | Move the radios away from metal and USB 3 ports; check the capacitor |
| Upload failed | Close the Arduino IDE, unplug and replug the board, and run the installer again |
| "No Arduino found" on a clone | It needs the CH340 driver (search "CH340 driver") |

The full details are in `docs/radio-link.md`.
