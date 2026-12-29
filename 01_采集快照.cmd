@echo off
cd /d "%~dp0"
".venv\Scripts\python.exe" scripts\research.py snapshot
pause
