@echo off
cd /d "%~dp0"
".venv\Scripts\python.exe" scripts\probe_lua.py
".venv\Scripts\python.exe" scripts\index_lua.py
pause
