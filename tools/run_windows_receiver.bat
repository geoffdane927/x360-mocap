@echo off
py -3 "%~dp0windows_receiver.py"
if errorlevel 1 pause
