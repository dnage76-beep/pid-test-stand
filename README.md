# PID Test Stand / Flight Controller Project

Derek Nagel and Adam, with faculty advisor (PD_Balance files).

## Scope decision (meeting Friday)

| Option | What it is | Difficulty |
|---|---|---|
| A. 2-DOF test stand | Combine the rotational balance arm and the translational EDF slider into one rig that holds a target elevation and orientation. Becomes a PID demonstrator for future classes. | Easier |
| B. Quadcopter | Write the flight controller ourselves. Existing frame allowed; loaner parts available, or buy and build our own. | Advanced |

## Before choosing: show work on both prototype stands

1. Rotational stand (MiniBalance / BalanceArm, Powerfun 50 mm EDF): get it running, tune PID on angle, log step responses.
2. Translational stand (PD_Slider / PD_Slider_FullRig, EDFSlide, SensorHolder): same for height.
3. Bring plots + a short pros/cons on Options A vs B to the Friday meeting.

## Source files from advisor (Drive "PD_Balance", read-only)

https://drive.google.com/drive/folders/1Mku-Wo3mMRabYpIR_g0q4Gb9Q3rjkxEA

- Rotational: `MiniBalance.iam`, `SingleArm.iam`, `BalanceArm*.ipt/.obj`, `Powerfun 50mm EDF_BalanceMount`
- Translational: `PD_Slider.iam`, `PD_Slider_FullRig.iam`, `PDSlider_base.ipt`, `PDSlider_retainer.ipt`, `EDFSlide.ipt`, `SensorHolder.ipt`, `Powerfun 50mm EDF_Mount`
- Electronics mounts: `ArduinoSideMount.ipt`, `Pixhawk6C Mount`
- Code: `arduino_code/` folder
- CAD is Autodesk Inventor (.ipt/.iam); .obj files are print/view exports.

## Team Drive folder

Tested code is also copied to Drive "Code": https://drive.google.com/drive/folders/1M7-UoCjRUQMudIcgJW2KuWnueBcg86gd

https://drive.google.com/drive/folders/1-04ZewLO69H1bG0jkMlBtNHujXGfzm-i (CAD, Test Data and Videos, Reports and Meetings)

## Our copy of the advisor files

Drive: PID Test Stand Project / Advisor Files (copy of PD_Balance)
https://drive.google.com/drive/folders/1x76WGZrJjX35_PgCv4Efn-hgDuuaHrRX

- 1 Inventor CAD (keep together): every .ipt/.iam, flat, plus the `2S 7.4V Li-PO Battery/` and `arduino uno/` component folders the assemblies reference. Download the whole folder before opening an assembly in Inventor.
- 2 Print and Export Files: OBJ/MTL/STL/STP exports.
- 3 Code and Simulation: `BalanceSim.m`, `arduino_gyro/` (MPU6050 readout only, no PID).
- 4 Vendor Component Models: battery, Arduino Uno, 10k pot and breadboard STEP models.
- Not copied: `OldVersions/` (Inventor backups), OBJ texture JPGs, extra GrabCAD renders and zips.

No slider (translational) code exists in the advisor folder.

## Layout

- `firmware/` Arduino / flight-controller code
  - `radio_flight/` flight Uno (Derek's laptop): ESC + sensors, takes throttle over nRF24, sends telemetry back
  - `radio_ground/` ground Uno (Adam's laptop): sends throttle, prints telemetry. Setup and safety: `docs/radio-link.md`
- `tools/throttle_gui.py` ESC throttle window with live plot (`python tools/throttle_gui.py`, close the Arduino IDE Serial Monitor first)
- `cad/` our modified parts (large binaries stay on Drive)
- `data/` test logs
- `docs/` reports, meeting notes
