@echo off
setlocal
set "APP_DIR=%~dp0"
set "CLI=%APP_DIR%build\bin\Debug\x64\re1999_cli.exe"
if not exist "%CLI%" set "CLI=%APP_DIR%build\bin\Release\x64\re1999_cli.exe"
if not exist "%CLI%" (
  echo [ERROR] re1999_cli.exe not found. Run app\build.cmd first. 1>&2
  exit /b 1
)
"%CLI%" ui %*
exit /b %ERRORLEVEL%
