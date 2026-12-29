@echo off
setlocal EnableExtensions
set "APP_DIR=%~dp0"
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Debug"

if /I "%CONFIG%"=="all" goto :build_all
if /I "%CONFIG%"=="Debug" goto :build_one
if /I "%CONFIG%"=="Release" goto :build_one
echo Usage: %~nx0 [Debug^|Release^|all] 1>&2
exit /b 2

:build_all
call "%~f0" Debug
if errorlevel 1 exit /b 1
call "%~f0" Release
exit /b %ERRORLEVEL%

:build_one
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
  echo [ERROR] vswhere.exe not found. Install Visual Studio 2022 with MSBuild. 1>&2
  exit /b 1
)
set "VSINSTALL="
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.Component.MSBuild -property installationPath`) do set "VSINSTALL=%%I"
if not defined VSINSTALL (
  echo [ERROR] No Visual Studio installation with MSBuild was found. 1>&2
  exit /b 1
)
set "MSBUILD=%VSINSTALL%\MSBuild\Current\Bin\amd64\MSBuild.exe"
if not exist "%MSBUILD%" set "MSBUILD=%VSINSTALL%\MSBuild\Current\Bin\MSBuild.exe"
if not exist "%MSBUILD%" (
  echo [ERROR] MSBuild.exe not found under "%VSINSTALL%". 1>&2
  exit /b 1
)

echo [build] Configuration=%CONFIG% Platform=x64
"%MSBUILD%" "%APP_DIR%Reverse1999Local.sln" /restore /m /nologo /verbosity:minimal /p:Configuration=%CONFIG% /p:Platform=x64
exit /b %ERRORLEVEL%
