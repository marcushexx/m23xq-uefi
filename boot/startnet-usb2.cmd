@echo off
wpeinit
setlocal enabledelayedexpansion
:again
pnputil /scan-devices >nul
ping -n 4 127.0.0.1 >nul
cls
ver
echo ===== M23 USB REPORT =====
echo --- USB
call :list "/class USB"
echo --- KEYBOARD
call :list "/class Keyboard"
echo --- PROBLEMS
call :list "/problem"
echo ===== END =====
ping -n 31 127.0.0.1 >nul
if exist X:\m23second goto done
echo 1 >X:\m23second
goto again
:list
set show=0
for /f "tokens=1,* delims=:" %%a in ('pnputil /enum-devices %~1') do for /f "tokens=*" %%c in ("%%b") do (
  if "%%a"=="Instance ID" (
    set "id=%%c"
    set show=1
    if "!id:~0,9!"=="ACPI\Qual" set show=0
    if !show!==1 echo %%c
  )
  if !show!==1 (
    if "%%a"=="Status" if not "%%c"=="Problem" echo      %%c
    if "%%a"=="Problem Code" echo      problem %%c
    if "%%a"=="Problem Status" echo      status %%c
  )
)
goto :eof
:done
