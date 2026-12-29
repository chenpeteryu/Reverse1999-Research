@echo off
setlocal EnableExtensions
set "APP_DIR=%~dp0"
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Debug"

if /I "%CONFIG%"=="Debug" goto :run
if /I "%CONFIG%"=="Release" goto :run
echo Usage: %~nx0 [Debug^|Release] 1>&2
exit /b 2

:run
call "%APP_DIR%build.cmd" "%CONFIG%"
if errorlevel 1 exit /b 1
set "TEST_EXE=%APP_DIR%build\bin\%CONFIG%\x64\re1999_tests.exe"
if not exist "%TEST_EXE%" (
  echo [ERROR] Test executable not found: "%TEST_EXE%" 1>&2
  exit /b 1
)
echo [test] "%TEST_EXE%"
"%TEST_EXE%"
exit /b %ERRORLEVEL%
