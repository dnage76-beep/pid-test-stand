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

https://drive.google.com/drive/folders/1-04ZewLO69H1bG0jkMlBtNHujXGfzm-i (CAD, Test Data and Videos, Reports and Meetings)

## Layout

- `firmware/` Arduino / flight-controller code
- `cad/` our modified parts (large binaries stay on Drive)
- `data/` test logs
- `docs/` reports, meeting notes
