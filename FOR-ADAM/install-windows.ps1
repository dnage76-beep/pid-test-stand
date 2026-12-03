# FOR ADAM: one-click setup for the EDF ground station (Windows).
# Installs the Arduino tools and the RF24 radio library, uploads radio_ground
# to your Arduino, then opens a monitor where you type throttle commands.
# Run it by double-clicking install-windows.bat.
#
#   -DryRun   do everything except upload (finds the board and compiles only)
#   -NoIde    don't open the Arduino IDE (only report where it is)
#
# Everything is scoped to this project: tools go in %LOCALAPPDATA%\edf-ground.
# The RF24 library goes in the normal Arduino libraries folder so the IDE can
# compile the sketch too.

param([switch]$DryRun, [switch]$NoIde)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

function Say($msg, $color = 'Cyan') { Write-Host $msg -ForegroundColor $color }
function Unzip($zip, $dest) {   # .NET unzip: works in every Windows PowerShell, unlike Expand-Archive
  Add-Type -AssemblyName System.IO.Compression.FileSystem
  [IO.Compression.ZipFile]::ExtractToDirectory($zip, $dest)
}
function Run-Cli { & $script:cli @args; if ($LASTEXITCODE -ne 0) { throw "arduino-cli $($args -join ' ') failed" } }

Say "`n=== EDF ground station setup (for Adam) ===`n" 'Green'

# 1. Arduino command-line tools (kept in their own folder, does not touch the Arduino IDE)
$tools = Join-Path $env:LOCALAPPDATA 'edf-ground'
$script:cli = Join-Path $tools 'arduino-cli.exe'
New-Item -ItemType Directory -Force $tools | Out-Null
if (-not (Test-Path $cli)) {
  Say '[1/5] Downloading Arduino tools...'
  $zip = Join-Path $tools 'arduino-cli.zip'
  Invoke-WebRequest 'https://downloads.arduino.cc/arduino-cli/arduino-cli_latest_Windows_64bit.zip' -OutFile $zip -UseBasicParsing
  Unzip $zip $tools
  Remove-Item $zip
} else { Say '[1/5] Arduino tools already downloaded.' }

# 2. Board support + radio library
Say '[2/5] Installing Arduino AVR board support and the RF24 library (first time takes a few minutes)...'
Run-Cli core update-index
Run-Cli core install arduino:avr
Run-Cli lib install 'RF24@1.6.2'

# 3. Find the sketch (from the downloaded repo, or fetch it from GitHub)
$sketch = Join-Path $PSScriptRoot '..\firmware\radio_ground'
if (-not (Test-Path (Join-Path $sketch 'radio_ground.ino'))) {
  Say '[3/5] Sketch not found next to this script, downloading it from GitHub...'
  $zip = Join-Path $tools 'repo.zip'
  Invoke-WebRequest 'https://github.com/dnage76-beep/pid-test-stand/archive/refs/heads/main.zip' -OutFile $zip -UseBasicParsing
  $old = Join-Path $tools 'pid-test-stand-main'
  if (Test-Path $old) { Remove-Item $old -Recurse -Force }
  Unzip $zip $tools
  Remove-Item $zip
  $sketch = Join-Path $tools 'pid-test-stand-main\firmware\radio_ground'
} else { Say '[3/5] Found the radio_ground sketch.' }
$sketch = (Resolve-Path $sketch).Path

# Arduino IDE: open the sketch in it (install the IDE if it's missing)
function Find-Ide {
  $c = @("$env:LOCALAPPDATA\Programs\Arduino IDE\Arduino IDE.exe",
         "$env:ProgramFiles\Arduino IDE\Arduino IDE.exe",
         "${env:ProgramFiles(x86)}\Arduino\arduino.exe",
         "$env:ProgramFiles\Arduino\arduino.exe")
  $c | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
}
function Open-Ide($sketchDir) {
  $ino = Join-Path $sketchDir 'radio_ground.ino'
  $ide = Find-Ide
  if (-not $ide) {
    $a = Read-Host 'Arduino IDE is not installed. Install it now? (Y/n)'
    if ($a -notmatch '^[nN]') {
      if (Get-Command winget -ErrorAction SilentlyContinue) {
        Say '      Installing Arduino IDE with winget...'
        winget install -e --id ArduinoSA.IDE.stable --accept-source-agreements --accept-package-agreements
        $ide = Find-Ide
      }
      if (-not $ide) { Start-Process 'https://www.arduino.cc/en/software'; Say '      Opened the download page. Install it, then open radio_ground.ino from:' 'Yellow'; Say "      $ino" 'Yellow'; return }
    } else { return }
  }
  if ($NoIde) { Say "      Arduino IDE found: $ide (not opened: -NoIde)"; return }
  Say '      Opening radio_ground in the Arduino IDE...'
  Start-Process -FilePath $ide -ArgumentList "`"$ino`""
}

# 4. Find the Arduino
Say '[4/5] Looking for your Arduino...'
$usbVids = @('0x2341', '0x2A03', '0x1A86', '0x0403', '0x10C4')   # Arduino, Arduino.org, CH340 clones, FTDI, CP210x
while ($true) {
  $list = (& $cli board list --format json | Out-String | ConvertFrom-Json).detected_ports
  $ports = @($list | Where-Object { $_.port.protocol -eq 'serial' -and ($_.matching_boards -or $usbVids -contains $_.port.properties.vid) })
  if ($ports.Count -gt 0) { break }
  Say 'No Arduino found. Plug it in with the USB cable, then press Enter.' 'Yellow'
  Read-Host | Out-Null
}
if ($ports.Count -eq 1) { $pick = $ports[0] }
else {
  Say 'More than one Arduino is plugged in:' 'Yellow'
  for ($i = 0; $i -lt $ports.Count; $i++) {
    $name = if ($ports[$i].matching_boards) { $ports[$i].matching_boards[0].name } else { 'USB serial board' }
    Write-Host "  $($i + 1)) $($ports[$i].port.address)  $name"
  }
  $pick = $ports[[int](Read-Host 'Type the number of YOUR ground-station Arduino') - 1]
}
$port = $pick.port.address
$fqbns = @()
if ($pick.matching_boards) { $fqbns += $pick.matching_boards[0].fqbn }
$fqbns += 'arduino:avr:uno', 'arduino:avr:nano:cpu=atmega328old', 'arduino:avr:nano:cpu=atmega328'
$fqbns = $fqbns | Select-Object -Unique
Say "      Using $port"

# 5. Compile + upload (tries Uno, then old/new-bootloader Nano for clones)
if ($DryRun) {
  Say "[5/5] DRY RUN: compiling for $($fqbns[0]) without uploading..."
  Run-Cli compile --fqbn $fqbns[0] $sketch
  Open-Ide $sketch
  Say "`nDry run OK. Would upload to $port as $($fqbns[0])." 'Green'
  exit 0
}
Say '[5/5] Uploading the ground-station sketch...'
$done = $false
foreach ($fqbn in $fqbns) {
  Say "      trying $fqbn"
  & $cli compile --fqbn $fqbn --upload --port $port $sketch
  if ($LASTEXITCODE -eq 0) { $done = $true; break }
}
if (-not $done) {
  Say "`nUpload failed. Close the Arduino IDE (it can hold the port), unplug and replug the board, and run this again." 'Red'
  exit 1
}

Open-Ide $sketch
Say @"

Uploaded! The sketch is open in the Arduino IDE, and the monitor opens below.
  * Only ONE program can use the board at a time: to use the IDE's Serial Monitor
    or to upload from the IDE, close this window first.
  * Wait for  # LINK UP  (Derek's side must be on)
  * Type a throttle 1000-1600 and press Enter, e.g. 1050
  * Type  s  and Enter to STOP
  * Close this window (or Ctrl+C) to quit. To reopen later, run this again
    or use the Arduino IDE Serial Monitor at 115200 baud, "Newline".
Columns: ms,throttle_us,height_cm,accZ_g,gyroX,gyroY,gyroZ,latched,killed,link_pct

"@ 'Green'
& $cli monitor -p $port -c baudrate=115200 -q
