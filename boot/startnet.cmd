@echo off
wpeinit
setlocal enabledelayedexpansion
echo M23: waiting for USB and storage...
pnputil /scan-devices >nul
ping -n 9 127.0.0.1 >nul
pnputil /scan-devices >nul
ping -n 16 127.0.0.1 >nul
(echo san
echo list disk)>X:\m23disk.txt
cls
ver
echo ===== M23 DISK REPORT =====
echo --- STORAGE
call :list "/class SCSIAdapter"
call :list "/class DiskDrive"
echo --- PROBLEMS
call :list "/problem"
reg query HKLM\SYSTEM\CurrentControlSet\Services\partmgr\Parameters /v SanPolicy | find "SanPolicy"
diskpart /s X:\m23disk.txt | find /v "Copyright"
echo ===== END =====
goto :eof
:list
set show=0
for /f "tokens=1,* delims=:" %%a in ('pnputil /enum-devices %~1') do for /f "tokens=*" %%c in ("%%b") do (
  if "%%a"=="Instance ID" (
    set "id=%%c"
    set show=1
    if "!id:~0,9!"=="ACPI\Qual" set show=0
    if "!id:~0,8!"=="ACPI\M23" set show=0
    if !show!==1 echo %%c
  )
  if !show!==1 (
    if "%%a"=="Status" if not "%%c"=="Problem" echo      %%c
    if "%%a"=="Problem Code" echo      problem %%c
    if "%%a"=="Problem Status" echo      status %%c
  )
)
goto :eof
