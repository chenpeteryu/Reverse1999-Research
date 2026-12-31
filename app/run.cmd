@echo off
setlocal
echo [Reverse1999] Starting local simulator...
call "%~dp0select-build.cmd" re1999_win.exe EXE
if not exist "%EXE%" (
  echo [ERROR] re1999_win.exe not found. Run app\build.cmd first. 1>&2
  exit /b 1
)
if "%~1"=="" goto gui
"%EXE%" %*
exit /b %errorlevel%
:gui
start "" "%EXE%"
exit /b 0
