# Slider stand wiring (Arduino Uno)

Full rig test sketch: `firmware/slider_all_sensors_test` (ultrasonic + BMI160 + ESC).

| Arduino pin | Connects to |
|---|---|
| 5V | HC-SR04 VCC |
| 3.3V | BMI160 VIN (CS left unconnected: module defaults to I2C) |
| GND (Uno has 3 pins) | HC-SR04 GND, BMI160 GND, ESC signal ground (SAO left unconnected; code tries 0x68 and 0x69) |
| D7 | HC-SR04 TRIG |
| D8 | HC-SR04 ECHO |
| D9 | ESC signal |
| A4 | BMI160 SDA |
| A5 | BMI160 SCL |
| (none) | ESC red BEC wire, taped off |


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

## BMI160 IMU (optional on slider; not the ESC)

6-axis accel/gyro, I2C. Height control uses the ultrasonic; BMI160 only helps for vertical acceleration/velocity later.

| BMI160 | Arduino Uno |
|---|---|
| VIN / VCC | 3.3V |
| GND | GND |
| SCL | A5 |
| SDA | A4 |
| SAO / SDO | unconnected (code auto-detects 0x68/0x69) |
| CS | unconnected (I2C is the default) |

## ESC: Hobbywing Skywalker

| Skywalker wire | Goes to |
|---|---|
| 3 motor-side wires | EDF motor's 3 wires, any order (swap two to reverse) |
| Thick red | Battery + |
| Thick black | Battery - |
| Thin plug white/yellow (signal) | Arduino D9 |
| Thin plug black/brown | Arduino GND |
| Thin plug red (BEC 5 V) | taped off while Arduino is on USB |

Arms at minimum throttle (1000 us): rising beeps, then a confirmation beep. If it beeps continuously, it is not seeing low throttle; recalibrate range (power up at 2000 us, wait for beeps, drop to 1000 us).

## Power path

Battery (2S 7.4 V LiPo per advisor CAD) -> ESC power leads (red +, black -). XT60/Deans connector; check polarity.
ESC 3 motor wires -> EDF motor 3 wires, any order. If the fan blows the wrong way, swap any two.
ESC servo lead: signal -> D9, ground -> GND, red BEC -> unconnected while Arduino is on USB.

Bring-up order: upload sketch with battery unplugged -> slider held or tethered -> plug battery -> wait for arm beeps -> type 1050, 1100, ... in small steps.
Unplug the battery first whenever touching wiring.

## Status
- [x] Ultrasonic reads steady distance (passed 2026-11-19) (`firmware/slider_ultrasonic_test`)
- [ ] ESC armed and fan spins from Arduino
- [ ] Hover throttle found
- [ ] PID closed loop
