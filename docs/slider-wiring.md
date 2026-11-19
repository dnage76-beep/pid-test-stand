# Slider stand wiring (Arduino Uno)

| From | To | Notes |
|---|---|---|
| HC-SR04 VCC | 5V | |
| HC-SR04 GND | GND | |
| HC-SR04 TRIG | D7 | |
| HC-SR04 ECHO | D8 | |
| ESC signal (white/yellow) | D9 | |
| ESC ground (black/brown) | GND | common ground with Arduino |
| ESC red (BEC 5V) | leave unconnected if Arduino is on USB | avoid two 5V sources fighting |

Sensor points at the slider (or at the floor/base from the slider), clear line of sight, no rail or wires in the beam. Valid range about 2 to 400 cm; under ~3 cm reads are unreliable.

## Power path

Battery (2S 7.4 V LiPo per advisor CAD) -> ESC power leads (red +, black -). XT60/Deans connector; check polarity.
ESC 3 motor wires -> EDF motor 3 wires, any order. If the fan blows the wrong way, swap any two.
ESC servo lead: signal -> D9, ground -> GND, red BEC -> unconnected while Arduino is on USB.

Bring-up order: upload sketch with battery unplugged -> slider held or tethered -> plug battery -> wait for arm beeps -> type 1050, 1100, ... in small steps.
Unplug the battery first whenever touching wiring.

## Status
- [ ] Ultrasonic reads steady distance (`firmware/slider_ultrasonic_test`)
- [ ] ESC armed and fan spins from Arduino
- [ ] Hover throttle found
- [ ] PID closed loop
