# Switch from the Arduino IDE demo to the hover window (same sketch, no re-upload).
# Closes the IDE so its Serial Monitor/Plotter releases COM3, then opens tools/throttle_gui.py.
Get-Process "Arduino IDE", "serial-monitor" -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Seconds 2
Start-Process pythonw -ArgumentList "`"$PSScriptRoot\throttle_gui.py`""
