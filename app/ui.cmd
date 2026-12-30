@echo off
setlocal
call "%~dp0select-build.cmd" re1999_cli.exe CLI
if not exist "%CLI%" (
  echo [ERROR] re1999_cli.exe not found. Run app\build.cmd first. 1>&2
  exit /b 1
)
"%CLI%" ui %*
exit /b %ERRORLEVEL%
