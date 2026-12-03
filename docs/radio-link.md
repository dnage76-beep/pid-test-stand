# Two-way nRF24L01+ link (Derek's laptop <-> Adam's laptop)

```
Adam's laptop --USB-- Ground Uno + nRF24  ))) 2.4 GHz (((  nRF24 + Flight Uno --USB-- Derek's laptop
                      radio_ground.ino                      radio_flight.ino
                      sends throttle 20x/s                  drives ESC, reads sensors,
                      prints telemetry                      sends telemetry back in each ACK
```

An nRF24L01+ can't plug into a laptop directly, so Adam's laptop also needs an Uno (or Nano) with a radio on it.

## Wiring

Both Unos wire the radio the same way, per `Arduino Uno Wiring Diagram.png` on Drive:

| nRF24L01+ | Uno |
|---|---|
| VCC | **3.3V** (never 5V) |
| GND | GND |
| CE | D6 |
| CSN | D10 |
| SCK | D13 |
| MOSI | D11 |
| MISO | D12 |
| IRQ | empty |

On **each** radio, solder or plug a 10-100 uF capacitor across VCC and GND, with the stripe (-) to GND and as close to the radio pins as you can. Without it the Uno's 3.3V pin sags when the radio transmits and packets drop. Use male-female jumpers, because the radio's 2x4 header shorts if you push it into a breadboard.

The flight Uno also has the HC-SR04 (D7/D8), the BMI160 (A4/A5) and the **ESC signal on D5** (not D9 as in the older test sketches). ESC signal ground goes to Uno GND; the ESC's red BEC wire stays unconnected while the Uno is on USB. See `slider-wiring.md` for the rest. The ground Uno has only the radio.

## Software (both laptops)

1. Arduino IDE -> Library Manager -> install **RF24 by TMRh20** (tested with 1.6.2).
2. Derek uploads `firmware/radio_flight` to the flight Uno. Adam uploads `firmware/radio_ground` to his Uno.
3. Open Serial Monitor on both: **115200 baud, line ending "Newline"**.

## Bring-up order (first time)

1. **Battery unplugged.** Power both Unos by USB only.
2. Both monitors should print `# nRF24 OK`. If one prints `NOT FOUND`, check that radio's 3.3V and its SPI wires.
3. Within a second, both print `# LINK UP`. Adam's monitor starts showing telemetry lines; move a hand over the ultrasonic and `height_cm` should change.
4. Check the failsafe: unplug Adam's USB. Derek's monitor prints `# LINK LOST` within 0.5 s. Plug it back in, and the link comes back.
5. Hold or tether the stand, plug in the battery and wait for the ESC arm beeps.
6. Adam types `1050`. The fan should spin slowly. Step up in small amounts. `s` stops it.

## Commands

| Who | Type | Effect |
|---|---|---|
| Adam | `1000`-`1600` | throttle in us (capped at 1600) |
| Adam | `s` or `0` | stop |
| Derek | `s` | **KILL**: motor off, Adam's commands ignored |
| Derek | `go` | release the kill (Adam must then retype a throttle) |

## Safety behavior (built in)

- **Link lost 0.5 s** -> the flight Uno cuts the motor and **latches** it off. Adam's side resets to 1000 and prints `LINK LOST`. When the link returns, the motor stays off until Adam types a throttle again; it never restarts by itself.
- **Flight Uno reboots** (for example a brownout when the ESC pulls hard): it boots latched, Adam's side notices and resets to 1000. Same rule: retype to restart.
- Throttle ramps up at most 400 us/s, so typing `1500` from idle takes about 1.25 s. Going down or stopping is instant.
- If the flight radio isn't detected at power-up, the motor never runs.

## Serial output (CSV, lines starting with `#` are messages)

Flight (Derek): `ms,throttle_us,height_cm,accZ_g,gyroX_dps,gyroY_dps,gyroZ_dps,link,latched,killed` at 20 Hz.
Ground (Adam): `ms,throttle_us,height_cm,accZ_g,gyroX_dps,gyroY_dps,gyroZ_dps,latched,killed,link_pct` at 10 Hz. `link_pct` is the percentage of packets delivered over the last second. 100 is normal; below about 80, move the radios apart from metal and USB 3 ports, or check the capacitor.

`ms` and the sensor values come from the flight Uno, so both logs line up.

## Things that look like bugs but aren't

- **Opening a Serial Monitor resets that Uno.** If you open the flight Uno's monitor while the fan is running, the motor stops and latches off. Adam's side resets to 1000 and asks him to retype. Open both monitors before you spin anything.
- `link_pct` is averaged over one second. Typing a throttle right as the flight Uno reboots gets reset to 1000 with a "Flight is latched off" message. That's the safety latch working; retype it.

## PC simulation (no hardware)

`test/radio_sim/` runs both real sketches together on a PC over a fake radio (3-deep FIFOs, auto-ack, ACK payloads, packet loss, outages) and checks 46 behaviors: link-up, ramp, stop latency, failsafe timing, no auto-restart, Derek's kill, flight reboot, 30% packet loss, missing radio/IMU/echo, and that the ESC never leaves 1000-1600 us. Run it with `sh test/radio_sim/run.sh` (needs `g++`). Re-run it after any change to either sketch.

## Changing the protocol

`PROTO_VER`, `RADIO_ADDR`, `RADIO_CH` and the `Cmd`/`Telem` structs are copied at the top of both sketches and **must match exactly**. If you change one, change both and bump `PROTO_VER`. A mismatched side ignores the packets, and the motor stays off.

If another group's nRF24 interferes on channel 108, change `RADIO_CH` (0-125) in both sketches.

## Status

- [x] Both sketches compile for the Uno and Nano (arduino:avr 1.8.8, RF24 1.6.2), no warnings
- [x] PC simulation: 46/46 checks pass (2026-12-03)
- [ ] LINK UP on hardware
- [ ] Failsafe tested by unplugging the ground Uno
- [ ] Fan spun from Adam's laptop
