#!/bin/bash
# FOR ADAM: one-click setup for the EDF ground station (Mac).
# Installs the Arduino tools and the RF24 radio library, uploads radio_ground
# to your Arduino, opens it in the Arduino IDE, then opens a monitor where you
# type throttle commands.
#
# Double-click this file. If macOS blocks it: right-click > Open > Open,
# or in Terminal run:  bash install-mac.command
#
# Everything is scoped to this project: tools go in ~/.edf-ground. The RF24
# library goes in the normal Arduino libraries folder so the IDE can compile it.
#   DRYRUN=1 bash install-mac.command   finds the board and compiles, no upload

set -u
cd "$(dirname "$0")"
say()  { printf '\033[36m%s\033[0m\n' "$*"; }
ok()   { printf '\033[32m%s\033[0m\n' "$*"; }
warn() { printf '\033[33m%s\033[0m\n' "$*"; }
die()  { printf '\033[31m%s\033[0m\n' "$*"; read -r -p "Press Enter to close."; exit 1; }

ok ""; ok "=== EDF ground station setup (for Adam) ==="; ok ""

TOOLS="$HOME/.edf-ground"; CLI="$TOOLS/arduino-cli"
mkdir -p "$TOOLS"

# 1. Arduino command-line tools
if [ ! -x "$CLI" ]; then
  say "[1/5] Downloading Arduino tools..."
  curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | BINDIR="$TOOLS" sh \
    || die "Download failed. Check your internet connection and run this again."
else say "[1/5] Arduino tools already downloaded."; fi

# 2. Board support + radio library
say "[2/5] Installing Arduino AVR board support and the RF24 library (first time takes a few minutes)..."
"$CLI" core update-index        || die "Could not update the board index."
"$CLI" core install arduino:avr || die "Could not install Arduino AVR boards."
"$CLI" lib install "RF24@1.6.2" || die "Could not install the RF24 library."

# 3. Find the sketch (from the downloaded repo, or fetch it from GitHub)
SKETCH="../firmware/radio_ground"
if [ ! -f "$SKETCH/radio_ground.ino" ]; then
  say "[3/5] Sketch not found next to this script, downloading it from GitHub..."
  rm -rf "$TOOLS/pid-test-stand-main"
  curl -fsSL -o "$TOOLS/repo.zip" https://github.com/dnage76-beep/pid-test-stand/archive/refs/heads/main.zip \
    && unzip -q -o "$TOOLS/repo.zip" -d "$TOOLS" && rm "$TOOLS/repo.zip" || die "Could not download the sketch."
  SKETCH="$TOOLS/pid-test-stand-main/firmware/radio_ground"
else say "[3/5] Found the radio_ground sketch."; fi
SKETCH="$(cd "$SKETCH" && pwd)"

# 4. Find the Arduino (Uno: cu.usbmodem*, CH340/FTDI clones: cu.usbserial* / cu.wchusbserial*)
say "[4/5] Looking for your Arduino..."
while true; do
  PORTS=()
  while IFS= read -r p; do PORTS+=("$p"); done < <("$CLI" board list 2>/dev/null | awk '$1 ~ /^\/dev\/cu\.(usbmodem|usbserial|wchusbserial)/ {print $1}')
  [ ${#PORTS[@]} -gt 0 ] && break
  warn "No Arduino found. Plug it in with the USB cable, then press Enter."
  warn "(A clone board with a CH340 chip may need its driver on older macOS: search 'CH340 mac driver'.)"
  read -r
done
if [ ${#PORTS[@]} -eq 1 ]; then PORT="${PORTS[0]}"
else
  warn "More than one Arduino is plugged in. Pick YOUR ground-station Arduino:"
  select PORT in "${PORTS[@]}"; do [ -n "$PORT" ] && break; done
fi
say "      Using $PORT"

open_ide() {
  INO="$SKETCH/radio_ground.ino"
  if open -Ra "Arduino IDE" 2>/dev/null; then
    say "      Opening radio_ground in the Arduino IDE..."; open -a "Arduino IDE" "$INO"
  elif open -Ra "Arduino" 2>/dev/null; then
    say "      Opening radio_ground in the Arduino IDE..."; open -a "Arduino" "$INO"
  else
    warn "      Arduino IDE is not installed. Opening the download page; after installing, open:"
    warn "      $INO"
    open "https://www.arduino.cc/en/software"
  fi
}

# 5. Compile + upload (tries Uno, then old/new-bootloader Nano for clones)
FQBNS=(arduino:avr:uno "arduino:avr:nano:cpu=atmega328old" "arduino:avr:nano:cpu=atmega328")
if [ "${DRYRUN:-0}" = "1" ]; then
  say "[5/5] DRY RUN: compiling without uploading..."
  "$CLI" compile --fqbn arduino:avr:uno "$SKETCH" || die "Compile failed."
  open_ide
  ok "Dry run OK. Would upload to $PORT."; exit 0
fi
say "[5/5] Uploading the ground-station sketch..."
DONE=0
for F in "${FQBNS[@]}"; do
  say "      trying $F"
  if "$CLI" compile --fqbn "$F" --upload --port "$PORT" "$SKETCH"; then DONE=1; break; fi
done
[ $DONE = 1 ] || die "Upload failed. Close the Arduino IDE (it can hold the port), unplug and replug the board, and run this again."

open_ide
ok ""
ok "Uploaded! The sketch is open in the Arduino IDE, and the monitor opens below."
ok "  * Only ONE program can use the board at a time: to use the IDE's Serial Monitor"
ok "    or to upload from the IDE, close this window first."
ok "  * Wait for  # LINK UP  (Derek's side must be on)"
ok "  * Type a throttle 1000-1600 and press Enter, e.g. 1050"
ok "  * Type  s  and Enter to STOP"
ok "  * Ctrl+C to quit. To reopen later, run this again or use the IDE Serial Monitor"
ok "    at 115200 baud, \"Newline\"."
ok "Columns: ms,throttle_us,height_cm,accZ_g,gyroX,gyroY,gyroZ,latched,killed,link_pct"
ok ""
"$CLI" monitor -p "$PORT" -c baudrate=115200 -q
