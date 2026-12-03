@echo off
REM FOR ADAM: double-click this file to set up the EDF ground station.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install-windows.ps1" %*
pause
