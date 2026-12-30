@echo off
setlocal
set "R_DEBUG=%~dp0build\bin\Debug\x64\%~1"
set "R_RELEASE=%~dp0build\bin\Release\x64\%~1"
set "SELECTED=%R_RELEASE%"
if not exist "%R_DEBUG%" goto done
if not exist "%R_RELEASE%" (
  set "SELECTED=%R_DEBUG%"
  goto done
)
rem Compare UTC timestamps without parsing locale-specific date strings.
powershell.exe -NoProfile -NonInteractive -Command "if ([IO.File]::GetLastWriteTimeUtc($env:R_DEBUG) -gt [IO.File]::GetLastWriteTimeUtc($env:R_RELEASE)) { exit 0 } else { exit 1 }"
if not errorlevel 1 set "SELECTED=%R_DEBUG%"
:done
endlocal & set "%~2=%SELECTED%"
exit /b 0
