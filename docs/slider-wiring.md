# Slider stand wiring (Arduino Uno)

| From | To | Notes |
|---|---|---|
| HC-SR04 VCC | 5V | |
| HC-SR04 GND | GND | |
| HC-SR04 TRIG | D7 | |
| HC-SR04 ECHO | D8 | |
| ESC signal (white/yellow) | D9 | next step |
| ESC ground (black/brown) | GND | common ground with Arduino |
| ESC red (BEC 5V) | leave unconnected if Arduino is on USB | avoid two 5V sources fighting |

Sensor points at the slider (or at the floor/base from the slider), clear line of sight, no rail or wires in the beam. Valid range about 2 to 400 cm; under ~3 cm reads are unreliable.

## Status
- [ ] Ultrasonic reads steady distance (`firmware/slider_ultrasonic_test`)
- [ ] ESC armed and fan spins from Arduino
- [ ] Hover throttle found
- [ ] PID closed loop
