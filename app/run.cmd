@echo off
setlocal
set "APP_DIR=%~dp0"
set "EXE=%APP_DIR%build\bin\Debug\x64\re1999_win.exe"
if not exist "%EXE%" set "EXE=%APP_DIR%build\bin\Release\x64\re1999_win.exe"
if not exist "%EXE%" (
  echo [ERROR] re1999_win.exe not found. Run app\build.cmd first. 1>&2
  exit /b 1
)
start "" "%EXE%" %*
exit /b 0
